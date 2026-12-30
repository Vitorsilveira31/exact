// Copies, equality and order of the types of syntax.h.
#include "syntax.h"

struct part_decl_list part_decl_list_clone(struct part_decl_list x) {
    struct part_decl_list copy = COPY(x);
    EACH (item, copy) *item = part_decl_clone(item);
    return copy;
}
bool part_decl_list_equal(struct part_decl_list a, struct part_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(part_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int part_decl_list_compare(struct part_decl_list a, struct part_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = part_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mark_list mark_list_clone(struct mark_list x) {
    struct mark_list copy = COPY(x);
    return copy;
}
bool mark_list_equal(struct mark_list a, struct mark_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mark_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mark_list_compare(struct mark_list a, struct mark_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mark_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct anatomy anatomy_clone(const struct anatomy *x) {
    struct anatomy copy = *x;
    copy.parts = part_decl_list_clone(copy.parts);
    copy.marks = mark_list_clone(copy.marks);
    return copy;
}
bool anatomy_equal(const struct anatomy *a, const struct anatomy *b) {
    return part_decl_list_equal(a->parts, b->parts) && mark_list_equal(a->marks, b->marks);
}
int anatomy_compare(const struct anatomy *a, const struct anatomy *b) {
    int order = part_decl_list_compare(a->parts, b->parts);
    return order ? order : mark_list_compare(a->marks, b->marks);
}
struct slice_syntax_span_pair_list slice_syntax_span_pair_list_clone(struct slice_syntax_span_pair_list x) {
    struct slice_syntax_span_pair_list copy = COPY(x);
    return copy;
}
bool slice_syntax_span_pair_list_equal(struct slice_syntax_span_pair_list a, struct slice_syntax_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_syntax_span_pair_list_compare(struct slice_syntax_span_pair_list a, struct slice_syntax_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span syntax_span_clone(struct syntax_span x) {
    return x;
}
struct part_decl part_decl_clone(const struct part_decl *x) {
    struct part_decl copy = *x;
    copy.groups = slice_syntax_span_pair_list_clone(copy.groups);
    return copy;
}
bool part_decl_equal(const struct part_decl *a, const struct part_decl *b) {
    return slice_equal(a->name, b->name) && slice_syntax_span_pair_list_equal(a->groups, b->groups) && syntax_span_equal(a->span, b->span);
}
int part_decl_compare(const struct part_decl *a, const struct part_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_syntax_span_pair_list_compare(a->groups, b->groups);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct mark mark_clone(const struct mark *x) {
    return *x;
}
bool mark_equal(const struct mark *a, const struct mark *b) {
    return slice_equal(a->part, b->part) && syntax_span_equal(a->span, b->span) && syntax_span_equal(a->node, b->node) && a->own == b->own;
}
int mark_compare(const struct mark *a, const struct mark *b) {
    int order = slice_compare(a->part, b->part);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = syntax_span_compare(a->node, b->node);
    return order ? order : (a->own > b->own) - (a->own < b->own);
}
struct syntax_span_syntax_span_map syntax_span_syntax_span_map_clone(struct syntax_span_syntax_span_map x) {
    struct syntax_span_syntax_span_map copy = COPY(x);
    return copy;
}
bool syntax_span_syntax_span_map_equal(struct syntax_span_syntax_span_map a, struct syntax_span_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_syntax_span_map_compare(struct syntax_span_syntax_span_map a, struct syntax_span_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_slice_pair_map syntax_span_syntax_span_slice_pair_map_clone(struct syntax_span_syntax_span_slice_pair_map x) {
    struct syntax_span_syntax_span_slice_pair_map copy = COPY(x);
    return copy;
}
bool syntax_span_syntax_span_slice_pair_map_equal(struct syntax_span_syntax_span_slice_pair_map a, struct syntax_span_syntax_span_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && syntax_span_slice_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_syntax_span_slice_pair_map_compare(struct syntax_span_syntax_span_slice_pair_map a, struct syntax_span_syntax_span_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_slice_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_syntax_span_syntax_span_pair_list_map u32_syntax_span_syntax_span_pair_list_map_clone(struct u32_syntax_span_syntax_span_pair_list_map x) {
    struct u32_syntax_span_syntax_span_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_syntax_span_pair_list_clone(item->value);
    }
    return copy;
}
bool u32_syntax_span_syntax_span_pair_list_map_equal(struct u32_syntax_span_syntax_span_pair_list_map a, struct u32_syntax_span_syntax_span_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && syntax_span_syntax_span_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_syntax_span_syntax_span_pair_list_map_compare(struct u32_syntax_span_syntax_span_pair_list_map a, struct u32_syntax_span_syntax_span_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = syntax_span_syntax_span_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expression_ranges expression_ranges_clone(const struct expression_ranges *x) {
    struct expression_ranges copy = *x;
    copy.value = u32_syntax_span_syntax_span_pair_list_map_clone(copy.value);
    return copy;
}
bool expression_ranges_equal(const struct expression_ranges *a, const struct expression_ranges *b) {
    return u32_syntax_span_syntax_span_pair_list_map_equal(a->value, b->value);
}
int expression_ranges_compare(const struct expression_ranges *a, const struct expression_ranges *b) {
    return u32_syntax_span_syntax_span_pair_list_map_compare(a->value, b->value);
}
struct name_spans name_spans_clone(const struct name_spans *x) {
    struct name_spans copy = *x;
    copy.extents = syntax_span_syntax_span_map_clone(copy.extents);
    copy.names = syntax_span_syntax_span_map_clone(copy.names);
    copy.sources = syntax_span_syntax_span_map_clone(copy.sources);
    copy.margin_values = syntax_span_syntax_span_slice_pair_map_clone(copy.margin_values);
    copy.expressions = expression_ranges_clone(&copy.expressions);
    copy.collections = copy.collections ? BOX(collection_syntax_clone(copy.collections)) : nullptr;
    copy.vnext = copy.vnext ? BOX(v_next_syntax_clone(copy.vnext)) : nullptr;
    return copy;
}
bool name_spans_equal(const struct name_spans *a, const struct name_spans *b) {
    return syntax_span_syntax_span_map_equal(a->extents, b->extents) && syntax_span_syntax_span_map_equal(a->names, b->names) && syntax_span_syntax_span_map_equal(a->sources, b->sources) && syntax_span_syntax_span_slice_pair_map_equal(a->margin_values, b->margin_values) && expression_ranges_equal(&a->expressions, &b->expressions) && (a->collections == b->collections || (a->collections && b->collections && collection_syntax_equal(a->collections, b->collections))) && (a->vnext == b->vnext || (a->vnext && b->vnext && v_next_syntax_equal(a->vnext, b->vnext)));
}
int name_spans_compare(const struct name_spans *a, const struct name_spans *b) {
    int order = syntax_span_syntax_span_map_compare(a->extents, b->extents);
    if (!order) order = syntax_span_syntax_span_map_compare(a->names, b->names);
    if (!order) order = syntax_span_syntax_span_map_compare(a->sources, b->sources);
    if (!order) order = syntax_span_syntax_span_slice_pair_map_compare(a->margin_values, b->margin_values);
    if (!order) order = expression_ranges_compare(&a->expressions, &b->expressions);
    if (!order) order = (!a->collections || !b->collections ? !!a->collections - !!b->collections : collection_syntax_compare(a->collections, b->collections));
    return order ? order : (!a->vnext || !b->vnext ? !!a->vnext - !!b->vnext : v_next_syntax_compare(a->vnext, b->vnext));
}
struct authored_attribute authored_attribute_clone(const struct authored_attribute *x) {
    return *x;
}
bool authored_attribute_equal(const struct authored_attribute *a, const struct authored_attribute *b) {
    return (a->attribute == b->attribute || (a->attribute && b->attribute && ast_attr_equal(a->attribute, b->attribute))) && (a->ranges == b->ranges || (a->ranges && b->ranges && name_spans_equal(a->ranges, b->ranges)));
}
int authored_attribute_compare(const struct authored_attribute *a, const struct authored_attribute *b) {
    int order = (!a->attribute || !b->attribute ? !!a->attribute - !!b->attribute : ast_attr_compare(a->attribute, b->attribute));
    return order ? order : (!a->ranges || !b->ranges ? !!a->ranges - !!b->ranges : name_spans_compare(a->ranges, b->ranges));
}
struct hidden hidden_clone(const struct hidden *x) {
    return *x;
}
bool hidden_equal(const struct hidden *a, const struct hidden *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->kind, b->kind) && slice_option_equal(a->component, b->component) && u32_u32_pair_option_equal(a->lines, b->lines);
}
int hidden_compare(const struct hidden *a, const struct hidden *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_option_compare(a->component, b->component);
    return order ? order : u32_u32_pair_option_compare(a->lines, b->lines);
}
struct ast_attr_list ast_attr_list_clone(struct ast_attr_list x) {
    struct ast_attr_list copy = COPY(x);
    EACH (item, copy) *item = ast_attr_clone(item);
    return copy;
}
bool ast_attr_list_equal(struct ast_attr_list a, struct ast_attr_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_attr_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_attr_list_compare(struct ast_attr_list a, struct ast_attr_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_attr_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_decl_list route_decl_list_clone(struct route_decl_list x) {
    struct route_decl_list copy = COPY(x);
    EACH (item, copy) *item = route_decl_clone(item);
    return copy;
}
bool route_decl_list_equal(struct route_decl_list a, struct route_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_decl_list_compare(struct route_decl_list a, struct route_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_syntax_span_list_pair_map slice_syntax_span_syntax_span_list_pair_map_clone(struct slice_syntax_span_syntax_span_list_pair_map x) {
    struct slice_syntax_span_syntax_span_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_syntax_span_list_pair_clone(&item->value);
    }
    return copy;
}
bool slice_syntax_span_syntax_span_list_pair_map_equal(struct slice_syntax_span_syntax_span_list_pair_map a, struct slice_syntax_span_syntax_span_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_syntax_span_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_syntax_span_list_pair_map_compare(struct slice_syntax_span_syntax_span_list_pair_map a, struct slice_syntax_span_syntax_span_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_syntax_span_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_redirect_decl_list route_redirect_decl_list_clone(struct route_redirect_decl_list x) {
    struct route_redirect_decl_list copy = COPY(x);
    EACH (item, copy) *item = route_redirect_decl_clone(item);
    return copy;
}
bool route_redirect_decl_list_equal(struct route_redirect_decl_list a, struct route_redirect_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_redirect_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_redirect_decl_list_compare(struct route_redirect_decl_list a, struct route_redirect_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_redirect_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct routes_decl routes_decl_clone(const struct routes_decl *x) {
    struct routes_decl copy = *x;
    copy.fields = ast_attr_list_clone(copy.fields);
    copy.rows = route_decl_list_clone(copy.rows);
    copy.fragments = slice_syntax_span_syntax_span_list_pair_map_clone(copy.fragments);
    copy.unused_rows = route_decl_list_clone(copy.unused_rows);
    copy.redirects = route_redirect_decl_list_clone(copy.redirects);
    return copy;
}
bool routes_decl_equal(const struct routes_decl *a, const struct routes_decl *b) {
    return slice_equal(a->slot, b->slot) && ast_attr_list_equal(a->fields, b->fields) && route_decl_list_equal(a->rows, b->rows) && slice_syntax_span_syntax_span_list_pair_map_equal(a->fragments, b->fragments) && route_decl_list_equal(a->unused_rows, b->unused_rows) && route_redirect_decl_list_equal(a->redirects, b->redirects) && syntax_span_equal(a->span, b->span);
}
int routes_decl_compare(const struct routes_decl *a, const struct routes_decl *b) {
    int order = slice_compare(a->slot, b->slot);
    if (!order) order = ast_attr_list_compare(a->fields, b->fields);
    if (!order) order = route_decl_list_compare(a->rows, b->rows);
    if (!order) order = slice_syntax_span_syntax_span_list_pair_map_compare(a->fragments, b->fragments);
    if (!order) order = route_decl_list_compare(a->unused_rows, b->unused_rows);
    if (!order) order = route_redirect_decl_list_compare(a->redirects, b->redirects);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct routes_decl_option routes_decl_option_clone(struct routes_decl_option x) {
    struct routes_decl_option copy = x;
    if (copy.some) copy.value = routes_decl_clone(&copy.value);
    return copy;
}
bool routes_decl_option_equal(struct routes_decl_option a, struct routes_decl_option b) {
    return a.some == b.some && (!a.some || routes_decl_equal(&a.value, &b.value));
}
int routes_decl_option_compare(struct routes_decl_option a, struct routes_decl_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return routes_decl_compare(&a.value, &b.value);
}
struct use_decl_list use_decl_list_clone(struct use_decl_list x) {
    struct use_decl_list copy = COPY(x);
    EACH (item, copy) *item = use_decl_clone(item);
    return copy;
}
bool use_decl_list_equal(struct use_decl_list a, struct use_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(use_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int use_decl_list_compare(struct use_decl_list a, struct use_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = use_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_decl_list font_decl_list_clone(struct font_decl_list x) {
    struct font_decl_list copy = COPY(x);
    EACH (item, copy) *item = font_decl_clone(item);
    return copy;
}
bool font_decl_list_equal(struct font_decl_list a, struct font_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int font_decl_list_compare(struct font_decl_list a, struct font_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sound_decl_list sound_decl_list_clone(struct sound_decl_list x) {
    struct sound_decl_list copy = COPY(x);
    return copy;
}
bool sound_decl_list_equal(struct sound_decl_list a, struct sound_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sound_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sound_decl_list_compare(struct sound_decl_list a, struct sound_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sound_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_shape_decl_list ast_shape_decl_list_clone(struct ast_shape_decl_list x) {
    struct ast_shape_decl_list copy = COPY(x);
    EACH (item, copy) *item = ast_shape_decl_clone(item);
    return copy;
}
bool ast_shape_decl_list_equal(struct ast_shape_decl_list a, struct ast_shape_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_shape_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_shape_decl_list_compare(struct ast_shape_decl_list a, struct ast_shape_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_shape_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_enum_decl_list ast_enum_decl_list_clone(struct ast_enum_decl_list x) {
    struct ast_enum_decl_list copy = COPY(x);
    EACH (item, copy) *item = ast_enum_decl_clone(item);
    return copy;
}
bool ast_enum_decl_list_equal(struct ast_enum_decl_list a, struct ast_enum_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_enum_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_enum_decl_list_compare(struct ast_enum_decl_list a, struct ast_enum_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_enum_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_decl_list style_decl_list_clone(struct style_decl_list x) {
    struct style_decl_list copy = COPY(x);
    EACH (item, copy) *item = style_decl_clone(item);
    return copy;
}
bool style_decl_list_equal(struct style_decl_list a, struct style_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_decl_list_compare(struct style_decl_list a, struct style_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyframes_decl_list keyframes_decl_list_clone(struct keyframes_decl_list x) {
    struct keyframes_decl_list copy = COPY(x);
    EACH (item, copy) *item = keyframes_decl_clone(item);
    return copy;
}
bool keyframes_decl_list_equal(struct keyframes_decl_list a, struct keyframes_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyframes_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int keyframes_decl_list_compare(struct keyframes_decl_list a, struct keyframes_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyframes_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct timeline_decl_list timeline_decl_list_clone(struct timeline_decl_list x) {
    struct timeline_decl_list copy = COPY(x);
    return copy;
}
bool timeline_decl_list_equal(struct timeline_decl_list a, struct timeline_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(timeline_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int timeline_decl_list_compare(struct timeline_decl_list a, struct timeline_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = timeline_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct color_profile_decl_list color_profile_decl_list_clone(struct color_profile_decl_list x) {
    struct color_profile_decl_list copy = COPY(x);
    EACH (item, copy) *item = color_profile_decl_clone(item);
    return copy;
}
bool color_profile_decl_list_equal(struct color_profile_decl_list a, struct color_profile_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(color_profile_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int color_profile_decl_list_compare(struct color_profile_decl_list a, struct color_profile_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = color_profile_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct theme_decl theme_decl_clone(const struct theme_decl *x) {
    struct theme_decl copy = *x;
    copy.entries = ast_attr_list_clone(copy.entries);
    return copy;
}
bool theme_decl_equal(const struct theme_decl *a, const struct theme_decl *b) {
    return ast_attr_list_equal(a->entries, b->entries) && syntax_span_equal(a->span, b->span);
}
int theme_decl_compare(const struct theme_decl *a, const struct theme_decl *b) {
    int order = ast_attr_list_compare(a->entries, b->entries);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct theme_decl_option theme_decl_option_clone(struct theme_decl_option x) {
    struct theme_decl_option copy = x;
    if (copy.some) copy.value = theme_decl_clone(&copy.value);
    return copy;
}
bool theme_decl_option_equal(struct theme_decl_option a, struct theme_decl_option b) {
    return a.some == b.some && (!a.some || theme_decl_equal(&a.value, &b.value));
}
int theme_decl_option_compare(struct theme_decl_option a, struct theme_decl_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return theme_decl_compare(&a.value, &b.value);
}
struct design_source design_source_clone(const struct design_source *x) {
    return *x;
}
bool design_source_equal(const struct design_source *a, const struct design_source *b) {
    return slice_equal(a->path, b->path) && slice_equal(a->home, b->home) && slice_equal(a->text, b->text) && a->source_id == b->source_id && a->bindable == b->bindable && slice_option_equal(a->package, b->package) && slice_option_equal(a->root, b->root);
}
int design_source_compare(const struct design_source *a, const struct design_source *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = slice_compare(a->home, b->home);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = (a->source_id > b->source_id) - (a->source_id < b->source_id);
    if (!order) order = (a->bindable > b->bindable) - (a->bindable < b->bindable);
    if (!order) order = slice_option_compare(a->package, b->package);
    return order ? order : slice_option_compare(a->root, b->root);
}
struct design_source_option design_source_option_clone(struct design_source_option x) {
    return x;
}
bool design_source_option_equal(struct design_source_option a, struct design_source_option b) {
    return a.some == b.some && (!a.some || design_source_equal(&a.value, &b.value));
}
int design_source_option_compare(struct design_source_option a, struct design_source_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return design_source_compare(&a.value, &b.value);
}
struct design_source_list design_source_list_clone(struct design_source_list x) {
    struct design_source_list copy = COPY(x);
    return copy;
}
bool design_source_list_equal(struct design_source_list a, struct design_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(design_source_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int design_source_list_compare(struct design_source_list a, struct design_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = design_source_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fn_decl_list fn_decl_list_clone(struct fn_decl_list x) {
    struct fn_decl_list copy = COPY(x);
    EACH (item, copy) *item = fn_decl_clone(item);
    return copy;
}
bool fn_decl_list_equal(struct fn_decl_list a, struct fn_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fn_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fn_decl_list_compare(struct fn_decl_list a, struct fn_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fn_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct source_decl_list source_decl_list_clone(struct source_decl_list x) {
    struct source_decl_list copy = COPY(x);
    EACH (item, copy) *item = source_decl_clone(item);
    return copy;
}
bool source_decl_list_equal(struct source_decl_list a, struct source_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(source_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int source_decl_list_compare(struct source_decl_list a, struct source_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = source_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_decl_list module_decl_list_clone(struct module_decl_list x) {
    struct module_decl_list copy = COPY(x);
    EACH (item, copy) *item = module_decl_clone(item);
    return copy;
}
bool module_decl_list_equal(struct module_decl_list a, struct module_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(module_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int module_decl_list_compare(struct module_decl_list a, struct module_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = module_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct test_decl_list test_decl_list_clone(struct test_decl_list x) {
    struct test_decl_list copy = COPY(x);
    EACH (item, copy) *item = test_decl_clone(item);
    return copy;
}
bool test_decl_list_equal(struct test_decl_list a, struct test_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(test_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int test_decl_list_compare(struct test_decl_list a, struct test_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = test_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct property_decl_list property_decl_list_clone(struct property_decl_list x) {
    struct property_decl_list copy = COPY(x);
    EACH (item, copy) *item = property_decl_clone(item);
    return copy;
}
bool property_decl_list_equal(struct property_decl_list a, struct property_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(property_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int property_decl_list_compare(struct property_decl_list a, struct property_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = property_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct test_steps_step_list test_steps_step_list_clone(struct test_steps_step_list x) {
    struct test_steps_step_list copy = COPY(x);
    EACH (item, copy) *item = test_steps_step_clone(item);
    return copy;
}
bool test_steps_step_list_equal(struct test_steps_step_list a, struct test_steps_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(test_steps_step_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int test_steps_step_list_compare(struct test_steps_step_list a, struct test_steps_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = test_steps_step_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_component_list ast_component_list_clone(struct ast_component_list x) {
    struct ast_component_list copy = COPY(x);
    EACH (item, copy) *item = ast_component_clone(item);
    return copy;
}
bool ast_component_list_equal(struct ast_component_list a, struct ast_component_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_component_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_component_list_compare(struct ast_component_list a, struct ast_component_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_component_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_ast_param_list syntax_ast_param_list_clone(struct syntax_ast_param_list x) {
    struct syntax_ast_param_list copy = COPY(x);
    EACH (item, copy) *item = syntax_ast_param_clone(item);
    return copy;
}
bool syntax_ast_param_list_equal(struct syntax_ast_param_list a, struct syntax_ast_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_ast_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_ast_param_list_compare(struct syntax_ast_param_list a, struct syntax_ast_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_ast_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_binding_list ast_binding_list_clone(struct ast_binding_list x) {
    struct ast_binding_list copy = COPY(x);
    EACH (item, copy) *item = ast_binding_clone(item);
    return copy;
}
bool ast_binding_list_equal(struct ast_binding_list a, struct ast_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_binding_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_binding_list_compare(struct ast_binding_list a, struct ast_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_binding_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct persist_list persist_list_clone(struct persist_list x) {
    struct persist_list copy = COPY(x);
    return copy;
}
bool persist_list_equal(struct persist_list a, struct persist_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(persist_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int persist_list_compare(struct persist_list a, struct persist_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = persist_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_decl_list resource_decl_list_clone(struct resource_decl_list x) {
    struct resource_decl_list copy = COPY(x);
    EACH (item, copy) *item = resource_decl_clone(item);
    return copy;
}
bool resource_decl_list_equal(struct resource_decl_list a, struct resource_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(resource_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int resource_decl_list_compare(struct resource_decl_list a, struct resource_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = resource_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct mutation_decl_list mutation_decl_list_clone(struct mutation_decl_list x) {
    struct mutation_decl_list copy = COPY(x);
    EACH (item, copy) *item = mutation_decl_clone(item);
    return copy;
}
bool mutation_decl_list_equal(struct mutation_decl_list a, struct mutation_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(mutation_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int mutation_decl_list_compare(struct mutation_decl_list a, struct mutation_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = mutation_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_action_list ast_action_list_clone(struct ast_action_list x) {
    struct ast_action_list copy = COPY(x);
    EACH (item, copy) *item = ast_action_clone(item);
    return copy;
}
bool ast_action_list_equal(struct ast_action_list a, struct ast_action_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_action_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_action_list_compare(struct ast_action_list a, struct ast_action_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_action_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct task_list task_list_clone(struct task_list x) {
    struct task_list copy = COPY(x);
    EACH (item, copy) *item = task_clone(item);
    return copy;
}
bool task_list_equal(struct task_list a, struct task_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(task_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int task_list_compare(struct task_list a, struct task_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = task_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sequence_list sequence_list_clone(struct sequence_list x) {
    struct sequence_list copy = COPY(x);
    EACH (item, copy) *item = sequence_clone(item);
    return copy;
}
bool sequence_list_equal(struct sequence_list a, struct sequence_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sequence_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sequence_list_compare(struct sequence_list a, struct sequence_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sequence_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tool_list tool_list_clone(struct tool_list x) {
    struct tool_list copy = COPY(x);
    EACH (item, copy) *item = tool_clone(item);
    return copy;
}
bool tool_list_equal(struct tool_list a, struct tool_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tool_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tool_list_compare(struct tool_list a, struct tool_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tool_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct requires_clause_list requires_clause_list_clone(struct requires_clause_list x) {
    struct requires_clause_list copy = COPY(x);
    EACH (item, copy) *item = requires_clause_clone(item);
    return copy;
}
bool requires_clause_list_equal(struct requires_clause_list a, struct requires_clause_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(requires_clause_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int requires_clause_list_compare(struct requires_clause_list a, struct requires_clause_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = requires_clause_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_list ast_node_list_clone(struct ast_node_list x) {
    struct ast_node_list copy = COPY(x);
    EACH (item, copy) *item = ast_node_clone(item);
    return copy;
}
bool ast_node_list_equal(struct ast_node_list a, struct ast_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_node_list_compare(struct ast_node_list a, struct ast_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_param_list component_param_list_clone(struct component_param_list x) {
    struct component_param_list copy = COPY(x);
    EACH (item, copy) *item = component_param_clone(item);
    return copy;
}
bool component_param_list_equal(struct component_param_list a, struct component_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_param_list_compare(struct component_param_list a, struct component_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_params_params syntax_params_params_clone(const struct syntax_params_params *x) {
    struct syntax_params_params copy = *x;
    copy.list = component_param_list_clone(copy.list);
    return copy;
}
bool syntax_params_params_equal(const struct syntax_params_params *a, const struct syntax_params_params *b) {
    return slice_option_equal(a->identity, b->identity) && slice_option_equal(a->package, b->package) && slice_option_equal(a->root, b->root) && component_param_list_equal(a->list, b->list);
}
int syntax_params_params_compare(const struct syntax_params_params *a, const struct syntax_params_params *b) {
    int order = slice_option_compare(a->identity, b->identity);
    if (!order) order = slice_option_compare(a->package, b->package);
    if (!order) order = slice_option_compare(a->root, b->root);
    return order ? order : component_param_list_compare(a->list, b->list);
}
struct members_line_list members_line_list_clone(struct members_line_list x) {
    struct members_line_list copy = COPY(x);
    return copy;
}
bool members_line_list_equal(struct members_line_list a, struct members_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(members_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int members_line_list_compare(struct members_line_list a, struct members_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = members_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct members_members members_members_clone(const struct members_members *x) {
    struct members_members copy = *x;
    copy.lines = members_line_list_clone(copy.lines);
    copy.props = slice_list_clone(copy.props);
    copy.outer = slice_bool_pair_list_clone(copy.outer);
    return copy;
}
bool members_members_equal(const struct members_members *a, const struct members_members *b) {
    return members_line_list_equal(a->lines, b->lines) && slice_list_equal(a->props, b->props) && slice_bool_pair_list_equal(a->outer, b->outer);
}
int members_members_compare(const struct members_members *a, const struct members_members *b) {
    int order = members_line_list_compare(a->lines, b->lines);
    if (!order) order = slice_list_compare(a->props, b->props);
    return order ? order : slice_bool_pair_list_compare(a->outer, b->outer);
}
struct ast_component ast_component_clone(const struct ast_component *x) {
    struct ast_component copy = *x;
    copy.props = syntax_ast_param_list_clone(copy.props);
    copy.binding = copy.binding ? BOX(*copy.binding) : nullptr;
    copy.injects = syntax_ast_param_list_clone(copy.injects);
    copy.provides = ast_binding_list_clone(copy.provides);
    copy.exposes = ast_binding_list_clone(copy.exposes);
    copy.states = ast_binding_list_clone(copy.states);
    copy.persist = persist_list_clone(copy.persist);
    copy.derives = ast_binding_list_clone(copy.derives);
    copy.resources = resource_decl_list_clone(copy.resources);
    copy.mutations = mutation_decl_list_clone(copy.mutations);
    copy.actions = ast_action_list_clone(copy.actions);
    copy.tasks = task_list_clone(copy.tasks);
    copy.sequences = sequence_list_clone(copy.sequences);
    copy.tools = tool_list_clone(copy.tools);
    copy.requires = requires_clause_list_clone(copy.requires);
    copy.properties = property_decl_list_clone(copy.properties);
    copy.view = ast_node_list_clone(copy.view);
    copy.params = syntax_params_params_clone(&copy.params);
    copy.anatomy = anatomy_clone(&copy.anatomy);
    copy.members = members_members_clone(&copy.members);
    return copy;
}
bool ast_component_equal(const struct ast_component *a, const struct ast_component *b) {
    return slice_equal(a->name, b->name) && syntax_ast_param_list_equal(a->props, b->props) && (a->binding == b->binding || (a->binding && b->binding && binding_pair_equal(a->binding, b->binding))) && syntax_ast_param_list_equal(a->injects, b->injects) && ast_binding_list_equal(a->provides, b->provides) && a->slot == b->slot && a->unnamed_slot == b->unnamed_slot && ast_binding_list_equal(a->exposes, b->exposes) && ast_binding_list_equal(a->states, b->states) && persist_list_equal(a->persist, b->persist) && ast_binding_list_equal(a->derives, b->derives) && resource_decl_list_equal(a->resources, b->resources) && mutation_decl_list_equal(a->mutations, b->mutations) && ast_action_list_equal(a->actions, b->actions) && task_list_equal(a->tasks, b->tasks) && sequence_list_equal(a->sequences, b->sequences) && tool_list_equal(a->tools, b->tools) && requires_clause_list_equal(a->requires, b->requires) && property_decl_list_equal(a->properties, b->properties) && ast_node_list_equal(a->view, b->view) && syntax_params_params_equal(&a->params, &b->params) && anatomy_equal(&a->anatomy, &b->anatomy) && members_members_equal(&a->members, &b->members) && syntax_span_equal(a->span, b->span);
}
int ast_component_compare(const struct ast_component *a, const struct ast_component *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_ast_param_list_compare(a->props, b->props);
    if (!order) order = (!a->binding || !b->binding ? !!a->binding - !!b->binding : binding_pair_compare(a->binding, b->binding));
    if (!order) order = syntax_ast_param_list_compare(a->injects, b->injects);
    if (!order) order = ast_binding_list_compare(a->provides, b->provides);
    if (!order) order = (a->slot > b->slot) - (a->slot < b->slot);
    if (!order) order = (a->unnamed_slot > b->unnamed_slot) - (a->unnamed_slot < b->unnamed_slot);
    if (!order) order = ast_binding_list_compare(a->exposes, b->exposes);
    if (!order) order = ast_binding_list_compare(a->states, b->states);
    if (!order) order = persist_list_compare(a->persist, b->persist);
    if (!order) order = ast_binding_list_compare(a->derives, b->derives);
    if (!order) order = resource_decl_list_compare(a->resources, b->resources);
    if (!order) order = mutation_decl_list_compare(a->mutations, b->mutations);
    if (!order) order = ast_action_list_compare(a->actions, b->actions);
    if (!order) order = task_list_compare(a->tasks, b->tasks);
    if (!order) order = sequence_list_compare(a->sequences, b->sequences);
    if (!order) order = tool_list_compare(a->tools, b->tools);
    if (!order) order = requires_clause_list_compare(a->requires, b->requires);
    if (!order) order = property_decl_list_compare(a->properties, b->properties);
    if (!order) order = ast_node_list_compare(a->view, b->view);
    if (!order) order = syntax_params_params_compare(&a->params, &b->params);
    if (!order) order = anatomy_compare(&a->anatomy, &b->anatomy);
    if (!order) order = members_members_compare(&a->members, &b->members);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct ast_component_option ast_component_option_clone(struct ast_component_option x) {
    struct ast_component_option copy = x;
    if (copy.some) copy.value = ast_component_clone(&copy.value);
    return copy;
}
bool ast_component_option_equal(struct ast_component_option a, struct ast_component_option b) {
    return a.some == b.some && (!a.some || ast_component_equal(&a.value, &b.value));
}
int ast_component_option_compare(struct ast_component_option a, struct ast_component_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_component_compare(&a.value, &b.value);
}
struct deferred_list deferred_list_clone(struct deferred_list x) {
    struct deferred_list copy = COPY(x);
    return copy;
}
bool deferred_list_equal(struct deferred_list a, struct deferred_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(deferred_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int deferred_list_compare(struct deferred_list a, struct deferred_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = deferred_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file ast_file_clone(const struct ast_file *x) {
    struct ast_file copy = *x;
    copy.names = name_spans_clone(&copy.names);
    copy.routes = routes_decl_option_clone(copy.routes);
    copy.uses = use_decl_list_clone(copy.uses);
    copy.fonts = font_decl_list_clone(copy.fonts);
    copy.sounds = sound_decl_list_clone(copy.sounds);
    copy.shapes = ast_shape_decl_list_clone(copy.shapes);
    copy.enums = ast_enum_decl_list_clone(copy.enums);
    copy.styles = style_decl_list_clone(copy.styles);
    copy.decorations = style_decl_list_clone(copy.decorations);
    copy.decoration_scopes = u32_slice_slice_pair_list_map_clone(copy.decoration_scopes);
    copy.atoms = style_decl_list_clone(copy.atoms);
    copy.atom_scopes = u32_slice_slice_pair_list_map_clone(copy.atom_scopes);
    copy.call_scopes = u32_slice_slice_pair_list_map_clone(copy.call_scopes);
    copy.keyframes = keyframes_decl_list_clone(copy.keyframes);
    copy.timelines = timeline_decl_list_clone(copy.timelines);
    copy.color_profiles = color_profile_decl_list_clone(copy.color_profiles);
    copy.theme = theme_decl_option_clone(copy.theme);
    copy.package_designs = design_source_list_clone(copy.package_designs);
    copy.library = slice_list_clone(copy.library);
    copy.library_packages = slice_list_clone(copy.library_packages);
    copy.fns = fn_decl_list_clone(copy.fns);
    copy.sources = source_decl_list_clone(copy.sources);
    copy.modules = module_decl_list_clone(copy.modules);
    copy.view_events = slice_slice_slice_list_map_shared_map_clone(copy.view_events);
    copy.tests = test_decl_list_clone(copy.tests);
    copy.properties = property_decl_list_clone(copy.properties);
    copy.launch = test_steps_step_list_clone(copy.launch);
    copy.components = ast_component_list_clone(copy.components);
    copy.members = ast_component_option_clone(copy.members);
    copy.deferred = deferred_list_clone(copy.deferred);
    return copy;
}
bool ast_file_equal(const struct ast_file *a, const struct ast_file *b) {
    return name_spans_equal(&a->names, &b->names) && routes_decl_option_equal(a->routes, b->routes) && use_decl_list_equal(a->uses, b->uses) && font_decl_list_equal(a->fonts, b->fonts) && sound_decl_list_equal(a->sounds, b->sounds) && ast_shape_decl_list_equal(a->shapes, b->shapes) && ast_enum_decl_list_equal(a->enums, b->enums) && style_decl_list_equal(a->styles, b->styles) && style_decl_list_equal(a->decorations, b->decorations) && u32_slice_slice_pair_list_map_equal(a->decoration_scopes, b->decoration_scopes) && style_decl_list_equal(a->atoms, b->atoms) && u32_slice_slice_pair_list_map_equal(a->atom_scopes, b->atom_scopes) && u32_slice_slice_pair_list_map_equal(a->call_scopes, b->call_scopes) && keyframes_decl_list_equal(a->keyframes, b->keyframes) && timeline_decl_list_equal(a->timelines, b->timelines) && color_profile_decl_list_equal(a->color_profiles, b->color_profiles) && theme_decl_option_equal(a->theme, b->theme) && design_source_option_equal(a->design, b->design) && design_source_list_equal(a->package_designs, b->package_designs) && slice_list_equal(a->library, b->library) && slice_list_equal(a->library_packages, b->library_packages) && fn_decl_list_equal(a->fns, b->fns) && source_decl_list_equal(a->sources, b->sources) && module_decl_list_equal(a->modules, b->modules) && slice_slice_slice_list_map_shared_map_equal(a->view_events, b->view_events) && test_decl_list_equal(a->tests, b->tests) && property_decl_list_equal(a->properties, b->properties) && test_steps_step_list_equal(a->launch, b->launch) && ast_component_list_equal(a->components, b->components) && ast_component_option_equal(a->members, b->members) && deferred_list_equal(a->deferred, b->deferred);
}
int ast_file_compare(const struct ast_file *a, const struct ast_file *b) {
    int order = name_spans_compare(&a->names, &b->names);
    if (!order) order = routes_decl_option_compare(a->routes, b->routes);
    if (!order) order = use_decl_list_compare(a->uses, b->uses);
    if (!order) order = font_decl_list_compare(a->fonts, b->fonts);
    if (!order) order = sound_decl_list_compare(a->sounds, b->sounds);
    if (!order) order = ast_shape_decl_list_compare(a->shapes, b->shapes);
    if (!order) order = ast_enum_decl_list_compare(a->enums, b->enums);
    if (!order) order = style_decl_list_compare(a->styles, b->styles);
    if (!order) order = style_decl_list_compare(a->decorations, b->decorations);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->decoration_scopes, b->decoration_scopes);
    if (!order) order = style_decl_list_compare(a->atoms, b->atoms);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->atom_scopes, b->atom_scopes);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->call_scopes, b->call_scopes);
    if (!order) order = keyframes_decl_list_compare(a->keyframes, b->keyframes);
    if (!order) order = timeline_decl_list_compare(a->timelines, b->timelines);
    if (!order) order = color_profile_decl_list_compare(a->color_profiles, b->color_profiles);
    if (!order) order = theme_decl_option_compare(a->theme, b->theme);
    if (!order) order = design_source_option_compare(a->design, b->design);
    if (!order) order = design_source_list_compare(a->package_designs, b->package_designs);
    if (!order) order = slice_list_compare(a->library, b->library);
    if (!order) order = slice_list_compare(a->library_packages, b->library_packages);
    if (!order) order = fn_decl_list_compare(a->fns, b->fns);
    if (!order) order = source_decl_list_compare(a->sources, b->sources);
    if (!order) order = module_decl_list_compare(a->modules, b->modules);
    if (!order) order = slice_slice_slice_list_map_shared_map_compare(a->view_events, b->view_events);
    if (!order) order = test_decl_list_compare(a->tests, b->tests);
    if (!order) order = property_decl_list_compare(a->properties, b->properties);
    if (!order) order = test_steps_step_list_compare(a->launch, b->launch);
    if (!order) order = ast_component_list_compare(a->components, b->components);
    if (!order) order = ast_component_option_compare(a->members, b->members);
    return order ? order : deferred_list_compare(a->deferred, b->deferred);
}
struct font_face_decl_list font_face_decl_list_clone(struct font_face_decl_list x) {
    struct font_face_decl_list copy = COPY(x);
    return copy;
}
bool font_face_decl_list_equal(struct font_face_decl_list a, struct font_face_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_face_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int font_face_decl_list_compare(struct font_face_decl_list a, struct font_face_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_face_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_decl font_decl_clone(const struct font_decl *x) {
    struct font_decl copy = *x;
    copy.faces = font_face_decl_list_clone(copy.faces);
    return copy;
}
bool font_decl_equal(const struct font_decl *a, const struct font_decl *b) {
    return slice_equal(a->name, b->name) && font_face_decl_list_equal(a->faces, b->faces) && syntax_span_equal(a->span, b->span);
}
int font_decl_compare(const struct font_decl *a, const struct font_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = font_face_decl_list_compare(a->faces, b->faces);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct sound_decl sound_decl_clone(const struct sound_decl *x) {
    return *x;
}
bool sound_decl_equal(const struct sound_decl *a, const struct sound_decl *b) {
    return slice_equal(a->source, b->source) && syntax_span_equal(a->span, b->span);
}
int sound_decl_compare(const struct sound_decl *a, const struct sound_decl *b) {
    int order = slice_compare(a->source, b->source);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct font_face_decl font_face_decl_clone(const struct font_face_decl *x) {
    return *x;
}
bool font_face_decl_equal(const struct font_face_decl *a, const struct font_face_decl *b) {
    return u16_x2_option_equal(a->weight, b->weight) && a->italic == b->italic && slice_equal(a->source, b->source) && syntax_span_equal(a->span, b->span);
}
int font_face_decl_compare(const struct font_face_decl *a, const struct font_face_decl *b) {
    int order = u16_x2_option_compare(a->weight, b->weight);
    if (!order) order = (a->italic > b->italic) - (a->italic < b->italic);
    if (!order) order = slice_compare(a->source, b->source);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct type_expr_list type_expr_list_clone(struct type_expr_list x) {
    struct type_expr_list copy = COPY(x);
    EACH (item, copy) *item = type_expr_clone(item);
    return copy;
}
bool type_expr_list_equal(struct type_expr_list a, struct type_expr_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(type_expr_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int type_expr_list_compare(struct type_expr_list a, struct type_expr_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = type_expr_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_expr_list_option type_expr_list_option_clone(struct type_expr_list_option x) {
    struct type_expr_list_option copy = x;
    if (copy.some) copy.value = type_expr_list_clone(copy.value);
    return copy;
}
bool type_expr_list_option_equal(struct type_expr_list_option a, struct type_expr_list_option b) {
    return a.some == b.some && (!a.some || type_expr_list_equal(a.value, b.value));
}
int type_expr_list_option_compare(struct type_expr_list_option a, struct type_expr_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_expr_list_compare(a.value, b.value);
}
struct type_expr type_expr_clone(const struct type_expr *x) {
    struct type_expr copy = *x;
    switch (copy.kind) {
    case TYPE_EXPR_ENUM:
        copy.enum_.values = slice_list_clone(copy.enum_.values);
        break;
    case TYPE_EXPR_OPTION:
        copy.option.item = copy.option.item ? BOX(type_expr_clone(copy.option.item)) : nullptr;
        break;
    case TYPE_EXPR_LIST:
        copy.list.item = copy.list.item ? BOX(type_expr_clone(copy.list.item)) : nullptr;
        break;
    case TYPE_EXPR_BOUNDED_LIST:
        copy.bounded_list.item = copy.bounded_list.item ? BOX(type_expr_clone(copy.bounded_list.item)) : nullptr;
        break;
    case TYPE_EXPR_ACTION:
        copy.action.params = type_expr_list_option_clone(copy.action.params);
        break;
    default:
        break;
    }
    return copy;
}
bool type_expr_equal(const struct type_expr *a, const struct type_expr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TYPE_EXPR_ENUM:
        return slice_list_equal(a->enum_.values, b->enum_.values) && syntax_span_equal(a->enum_.span, b->enum_.span);
    case TYPE_EXPR_ID:
        return slice_equal(a->id.entity, b->id.entity) && a->id.carrier == b->id.carrier && syntax_span_equal(a->id.span, b->id.span);
    case TYPE_EXPR_NAMED:
        return slice_equal(a->named.name, b->named.name) && syntax_span_equal(a->named.span, b->named.span);
    case TYPE_EXPR_OPTION:
        return (a->option.item == b->option.item || (a->option.item && b->option.item && type_expr_equal(a->option.item, b->option.item))) && syntax_span_equal(a->option.span, b->option.span);
    case TYPE_EXPR_LIST:
        return (a->list.item == b->list.item || (a->list.item && b->list.item && type_expr_equal(a->list.item, b->list.item))) && syntax_span_equal(a->list.span, b->list.span);
    case TYPE_EXPR_BOUNDED_LIST:
        return (a->bounded_list.item == b->bounded_list.item || (a->bounded_list.item && b->bounded_list.item && type_expr_equal(a->bounded_list.item, b->bounded_list.item))) && a->bounded_list.maximum == b->bounded_list.maximum && syntax_span_equal(a->bounded_list.span, b->bounded_list.span);
    case TYPE_EXPR_ACTION:
        return type_expr_list_option_equal(a->action.params, b->action.params) && syntax_span_equal(a->action.span, b->action.span);
    case TYPE_EXPR_INFER:
        return syntax_span_equal(a->infer, b->infer);
    default:
        return true;
    }
}
int type_expr_compare(const struct type_expr *a, const struct type_expr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TYPE_EXPR_ENUM: {
        int order = slice_list_compare(a->enum_.values, b->enum_.values);
        return order ? order : syntax_span_compare(a->enum_.span, b->enum_.span);
    }
    case TYPE_EXPR_ID: {
        int order = slice_compare(a->id.entity, b->id.entity);
        if (!order) order = (a->id.carrier > b->id.carrier) - (a->id.carrier < b->id.carrier);
        return order ? order : syntax_span_compare(a->id.span, b->id.span);
    }
    case TYPE_EXPR_NAMED: {
        int order = slice_compare(a->named.name, b->named.name);
        return order ? order : syntax_span_compare(a->named.span, b->named.span);
    }
    case TYPE_EXPR_OPTION: {
        int order = (!a->option.item || !b->option.item ? !!a->option.item - !!b->option.item : type_expr_compare(a->option.item, b->option.item));
        return order ? order : syntax_span_compare(a->option.span, b->option.span);
    }
    case TYPE_EXPR_LIST: {
        int order = (!a->list.item || !b->list.item ? !!a->list.item - !!b->list.item : type_expr_compare(a->list.item, b->list.item));
        return order ? order : syntax_span_compare(a->list.span, b->list.span);
    }
    case TYPE_EXPR_BOUNDED_LIST: {
        int order = (!a->bounded_list.item || !b->bounded_list.item ? !!a->bounded_list.item - !!b->bounded_list.item : type_expr_compare(a->bounded_list.item, b->bounded_list.item));
        if (!order) order = (a->bounded_list.maximum > b->bounded_list.maximum) - (a->bounded_list.maximum < b->bounded_list.maximum);
        return order ? order : syntax_span_compare(a->bounded_list.span, b->bounded_list.span);
    }
    case TYPE_EXPR_ACTION: {
        int order = type_expr_list_option_compare(a->action.params, b->action.params);
        return order ? order : syntax_span_compare(a->action.span, b->action.span);
    }
    case TYPE_EXPR_INFER: {
        return syntax_span_compare(a->infer, b->infer);
    }
    default:
        return 0;
    }
}
struct template_part_list template_part_list_clone(struct template_part_list x) {
    struct template_part_list copy = COPY(x);
    EACH (item, copy) *item = template_part_clone(item);
    return copy;
}
bool template_part_list_equal(struct template_part_list a, struct template_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(template_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int template_part_list_compare(struct template_part_list a, struct template_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = template_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_list expr_list_clone(struct expr_list x) {
    struct expr_list copy = COPY(x);
    EACH (item, copy) *item = expr_clone(item);
    return copy;
}
bool expr_list_equal(struct expr_list a, struct expr_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_list_compare(struct expr_list a, struct expr_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct enum_match_arm_list enum_match_arm_list_clone(struct enum_match_arm_list x) {
    struct enum_match_arm_list copy = COPY(x);
    EACH (item, copy) *item = enum_match_arm_clone(item);
    return copy;
}
bool enum_match_arm_list_equal(struct enum_match_arm_list a, struct enum_match_arm_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(enum_match_arm_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int enum_match_arm_list_compare(struct enum_match_arm_list a, struct enum_match_arm_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = enum_match_arm_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr expr_clone(const struct expr *x) {
    struct expr copy = *x;
    switch (copy.kind) {
    case EXPR_TEMPLATE:
        copy.template.parts = template_part_list_clone(copy.template.parts);
        break;
    case EXPR_LIST:
        copy.list.items = expr_list_clone(copy.list.items);
        break;
    case EXPR_SOME:
        copy.some.value = copy.some.value ? BOX(expr_clone(copy.some.value)) : nullptr;
        break;
    case EXPR_MEMBER:
        copy.member.base = copy.member.base ? BOX(expr_clone(copy.member.base)) : nullptr;
        break;
    case EXPR_RECORD_UPDATE:
        copy.record_update.base = copy.record_update.base ? BOX(expr_clone(copy.record_update.base)) : nullptr;
        copy.record_update.fields = expr_list_clone(copy.record_update.fields);
        break;
    case EXPR_CALL:
        copy.call.args = expr_list_clone(copy.call.args);
        break;
    case EXPR_NAMED_ARG:
        copy.named_arg.value = copy.named_arg.value ? BOX(expr_clone(copy.named_arg.value)) : nullptr;
        break;
    case EXPR_UNARY:
        copy.unary.operand = copy.unary.operand ? BOX(expr_clone(copy.unary.operand)) : nullptr;
        break;
    case EXPR_BINARY:
        copy.binary.left = copy.binary.left ? BOX(expr_clone(copy.binary.left)) : nullptr;
        copy.binary.right = copy.binary.right ? BOX(expr_clone(copy.binary.right)) : nullptr;
        break;
    case EXPR_TERNARY:
        copy.ternary.condition = copy.ternary.condition ? BOX(expr_clone(copy.ternary.condition)) : nullptr;
        copy.ternary.yes = copy.ternary.yes ? BOX(expr_clone(copy.ternary.yes)) : nullptr;
        copy.ternary.no = copy.ternary.no ? BOX(expr_clone(copy.ternary.no)) : nullptr;
        break;
    case EXPR_MATCH:
        copy.match.subject = copy.match.subject ? BOX(expr_clone(copy.match.subject)) : nullptr;
        copy.match.some = copy.match.some ? BOX(expr_clone(copy.match.some)) : nullptr;
        copy.match.none = copy.match.none ? BOX(expr_clone(copy.match.none)) : nullptr;
        break;
    case EXPR_PARSE_ID:
        copy.parse_id.expr = copy.parse_id.expr ? BOX(expr_clone(copy.parse_id.expr)) : nullptr;
        break;
    case EXPR_ENUM_VARIANT:
        copy.enum_variant.args = expr_list_clone(copy.enum_variant.args);
        break;
    case EXPR_ENUM_MATCH:
        copy.enum_match.subject = copy.enum_match.subject ? BOX(expr_clone(copy.enum_match.subject)) : nullptr;
        copy.enum_match.outcome = copy.enum_match.outcome ? BOX(outcome_subject_clone(copy.enum_match.outcome)) : nullptr;
        copy.enum_match.arms = enum_match_arm_list_clone(copy.enum_match.arms);
        break;
    case EXPR_OUTCOME_IS:
        copy.outcome_is.subject = copy.outcome_is.subject ? BOX(expr_clone(copy.outcome_is.subject)) : nullptr;
        break;
    case EXPR_ARROW:
        copy.arrow.params = slice_list_clone(copy.arrow.params);
        copy.arrow.body = copy.arrow.body ? BOX(expr_clone(copy.arrow.body)) : nullptr;
        break;
    case EXPR_LET:
        copy.let.value = copy.let.value ? BOX(expr_clone(copy.let.value)) : nullptr;
        copy.let.body = copy.let.body ? BOX(expr_clone(copy.let.body)) : nullptr;
        break;
    case EXPR_TYPED:
        copy.typed.value = copy.typed.value ? BOX(expr_clone(copy.typed.value)) : nullptr;
        copy.typed.type = type_expr_clone(&copy.typed.type);
        break;
    default:
        break;
    }
    return copy;
}
bool expr_equal(const struct expr *a, const struct expr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EXPR_NUMBER:
        return a->number.value == b->number.value && syntax_span_equal(a->number.span, b->number.span);
    case EXPR_STR:
        return slice_equal(a->str.text, b->str.text) && syntax_span_equal(a->str.span, b->str.span);
    case EXPR_TEMPLATE:
        return template_part_list_equal(a->template.parts, b->template.parts) && syntax_span_equal(a->template.span, b->template.span);
    case EXPR_BOOL:
        return a->bool_.value == b->bool_.value && syntax_span_equal(a->bool_.span, b->bool_.span);
    case EXPR_NONE:
        return syntax_span_equal(a->none, b->none);
    case EXPR_LIST:
        return expr_list_equal(a->list.items, b->list.items) && syntax_span_equal(a->list.span, b->list.span);
    case EXPR_SOME:
        return (a->some.value == b->some.value || (a->some.value && b->some.value && expr_equal(a->some.value, b->some.value))) && syntax_span_equal(a->some.span, b->some.span);
    case EXPR_IDENT:
        return slice_equal(a->ident.name, b->ident.name) && syntax_span_equal(a->ident.span, b->ident.span);
    case EXPR_MEMBER:
        return (a->member.base == b->member.base || (a->member.base && b->member.base && expr_equal(a->member.base, b->member.base))) && slice_equal(a->member.field, b->member.field) && syntax_span_equal(a->member.span, b->member.span);
    case EXPR_RECORD_UPDATE:
        return (a->record_update.base == b->record_update.base || (a->record_update.base && b->record_update.base && expr_equal(a->record_update.base, b->record_update.base))) && expr_list_equal(a->record_update.fields, b->record_update.fields) && syntax_span_equal(a->record_update.span, b->record_update.span);
    case EXPR_CALL:
        return slice_equal(a->call.name, b->call.name) && expr_list_equal(a->call.args, b->call.args) && syntax_span_equal(a->call.span, b->call.span);
    case EXPR_NAMED_ARG:
        return slice_equal(a->named_arg.name, b->named_arg.name) && (a->named_arg.value == b->named_arg.value || (a->named_arg.value && b->named_arg.value && expr_equal(a->named_arg.value, b->named_arg.value))) && syntax_span_equal(a->named_arg.span, b->named_arg.span);
    case EXPR_UNARY:
        return a->unary.op == b->unary.op && (a->unary.operand == b->unary.operand || (a->unary.operand && b->unary.operand && expr_equal(a->unary.operand, b->unary.operand))) && syntax_span_equal(a->unary.span, b->unary.span);
    case EXPR_BINARY:
        return a->binary.op == b->binary.op && (a->binary.left == b->binary.left || (a->binary.left && b->binary.left && expr_equal(a->binary.left, b->binary.left))) && (a->binary.right == b->binary.right || (a->binary.right && b->binary.right && expr_equal(a->binary.right, b->binary.right))) && syntax_span_equal(a->binary.span, b->binary.span);
    case EXPR_TERNARY:
        return (a->ternary.condition == b->ternary.condition || (a->ternary.condition && b->ternary.condition && expr_equal(a->ternary.condition, b->ternary.condition))) && (a->ternary.yes == b->ternary.yes || (a->ternary.yes && b->ternary.yes && expr_equal(a->ternary.yes, b->ternary.yes))) && (a->ternary.no == b->ternary.no || (a->ternary.no && b->ternary.no && expr_equal(a->ternary.no, b->ternary.no))) && syntax_span_equal(a->ternary.span, b->ternary.span);
    case EXPR_MATCH:
        return (a->match.subject == b->match.subject || (a->match.subject && b->match.subject && expr_equal(a->match.subject, b->match.subject))) && slice_equal(a->match.var, b->match.var) && (a->match.some == b->match.some || (a->match.some && b->match.some && expr_equal(a->match.some, b->match.some))) && (a->match.none == b->match.none || (a->match.none && b->match.none && expr_equal(a->match.none, b->match.none))) && syntax_span_equal(a->match.span, b->match.span);
    case EXPR_PARSE_ID:
        return slice_equal(a->parse_id.entity, b->parse_id.entity) && a->parse_id.carrier == b->parse_id.carrier && (a->parse_id.expr == b->parse_id.expr || (a->parse_id.expr && b->parse_id.expr && expr_equal(a->parse_id.expr, b->parse_id.expr))) && syntax_span_equal(a->parse_id.span, b->parse_id.span);
    case EXPR_ENUM_VARIANT:
        return slice_equal(a->enum_variant.enum_name, b->enum_variant.enum_name) && slice_equal(a->enum_variant.variant, b->enum_variant.variant) && expr_list_equal(a->enum_variant.args, b->enum_variant.args) && syntax_span_equal(a->enum_variant.span, b->enum_variant.span);
    case EXPR_ENUM_MATCH:
        return (a->enum_match.subject == b->enum_match.subject || (a->enum_match.subject && b->enum_match.subject && expr_equal(a->enum_match.subject, b->enum_match.subject))) && (a->enum_match.outcome == b->enum_match.outcome || (a->enum_match.outcome && b->enum_match.outcome && outcome_subject_equal(a->enum_match.outcome, b->enum_match.outcome))) && enum_match_arm_list_equal(a->enum_match.arms, b->enum_match.arms) && syntax_span_equal(a->enum_match.span, b->enum_match.span);
    case EXPR_HOLE:
        return syntax_span_equal(a->hole, b->hole);
    case EXPR_OUTCOME_IS:
        return (a->outcome_is.subject == b->outcome_is.subject || (a->outcome_is.subject && b->outcome_is.subject && expr_equal(a->outcome_is.subject, b->outcome_is.subject))) && a->outcome_is.variant == b->outcome_is.variant && syntax_span_equal(a->outcome_is.span, b->outcome_is.span);
    case EXPR_ARROW:
        return slice_list_equal(a->arrow.params, b->arrow.params) && (a->arrow.body == b->arrow.body || (a->arrow.body && b->arrow.body && expr_equal(a->arrow.body, b->arrow.body))) && syntax_span_equal(a->arrow.span, b->arrow.span);
    case EXPR_LET:
        return slice_equal(a->let.name, b->let.name) && (a->let.value == b->let.value || (a->let.value && b->let.value && expr_equal(a->let.value, b->let.value))) && (a->let.body == b->let.body || (a->let.body && b->let.body && expr_equal(a->let.body, b->let.body))) && syntax_span_equal(a->let.span, b->let.span);
    case EXPR_TYPED:
        return (a->typed.value == b->typed.value || (a->typed.value && b->typed.value && expr_equal(a->typed.value, b->typed.value))) && type_expr_equal(&a->typed.type, &b->typed.type) && syntax_span_equal(a->typed.span, b->typed.span);
    default:
        return true;
    }
}
int expr_compare(const struct expr *a, const struct expr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EXPR_NUMBER: {
        int order = (a->number.value > b->number.value) - (a->number.value < b->number.value);
        return order ? order : syntax_span_compare(a->number.span, b->number.span);
    }
    case EXPR_STR: {
        int order = slice_compare(a->str.text, b->str.text);
        return order ? order : syntax_span_compare(a->str.span, b->str.span);
    }
    case EXPR_TEMPLATE: {
        int order = template_part_list_compare(a->template.parts, b->template.parts);
        return order ? order : syntax_span_compare(a->template.span, b->template.span);
    }
    case EXPR_BOOL: {
        int order = (a->bool_.value > b->bool_.value) - (a->bool_.value < b->bool_.value);
        return order ? order : syntax_span_compare(a->bool_.span, b->bool_.span);
    }
    case EXPR_NONE: {
        return syntax_span_compare(a->none, b->none);
    }
    case EXPR_LIST: {
        int order = expr_list_compare(a->list.items, b->list.items);
        return order ? order : syntax_span_compare(a->list.span, b->list.span);
    }
    case EXPR_SOME: {
        int order = (!a->some.value || !b->some.value ? !!a->some.value - !!b->some.value : expr_compare(a->some.value, b->some.value));
        return order ? order : syntax_span_compare(a->some.span, b->some.span);
    }
    case EXPR_IDENT: {
        int order = slice_compare(a->ident.name, b->ident.name);
        return order ? order : syntax_span_compare(a->ident.span, b->ident.span);
    }
    case EXPR_MEMBER: {
        int order = (!a->member.base || !b->member.base ? !!a->member.base - !!b->member.base : expr_compare(a->member.base, b->member.base));
        if (!order) order = slice_compare(a->member.field, b->member.field);
        return order ? order : syntax_span_compare(a->member.span, b->member.span);
    }
    case EXPR_RECORD_UPDATE: {
        int order = (!a->record_update.base || !b->record_update.base ? !!a->record_update.base - !!b->record_update.base : expr_compare(a->record_update.base, b->record_update.base));
        if (!order) order = expr_list_compare(a->record_update.fields, b->record_update.fields);
        return order ? order : syntax_span_compare(a->record_update.span, b->record_update.span);
    }
    case EXPR_CALL: {
        int order = slice_compare(a->call.name, b->call.name);
        if (!order) order = expr_list_compare(a->call.args, b->call.args);
        return order ? order : syntax_span_compare(a->call.span, b->call.span);
    }
    case EXPR_NAMED_ARG: {
        int order = slice_compare(a->named_arg.name, b->named_arg.name);
        if (!order) order = (!a->named_arg.value || !b->named_arg.value ? !!a->named_arg.value - !!b->named_arg.value : expr_compare(a->named_arg.value, b->named_arg.value));
        return order ? order : syntax_span_compare(a->named_arg.span, b->named_arg.span);
    }
    case EXPR_UNARY: {
        int order = (a->unary.op > b->unary.op) - (a->unary.op < b->unary.op);
        if (!order) order = (!a->unary.operand || !b->unary.operand ? !!a->unary.operand - !!b->unary.operand : expr_compare(a->unary.operand, b->unary.operand));
        return order ? order : syntax_span_compare(a->unary.span, b->unary.span);
    }
    case EXPR_BINARY: {
        int order = (a->binary.op > b->binary.op) - (a->binary.op < b->binary.op);
        if (!order) order = (!a->binary.left || !b->binary.left ? !!a->binary.left - !!b->binary.left : expr_compare(a->binary.left, b->binary.left));
        if (!order) order = (!a->binary.right || !b->binary.right ? !!a->binary.right - !!b->binary.right : expr_compare(a->binary.right, b->binary.right));
        return order ? order : syntax_span_compare(a->binary.span, b->binary.span);
    }
    case EXPR_TERNARY: {
        int order = (!a->ternary.condition || !b->ternary.condition ? !!a->ternary.condition - !!b->ternary.condition : expr_compare(a->ternary.condition, b->ternary.condition));
        if (!order) order = (!a->ternary.yes || !b->ternary.yes ? !!a->ternary.yes - !!b->ternary.yes : expr_compare(a->ternary.yes, b->ternary.yes));
        if (!order) order = (!a->ternary.no || !b->ternary.no ? !!a->ternary.no - !!b->ternary.no : expr_compare(a->ternary.no, b->ternary.no));
        return order ? order : syntax_span_compare(a->ternary.span, b->ternary.span);
    }
    case EXPR_MATCH: {
        int order = (!a->match.subject || !b->match.subject ? !!a->match.subject - !!b->match.subject : expr_compare(a->match.subject, b->match.subject));
        if (!order) order = slice_compare(a->match.var, b->match.var);
        if (!order) order = (!a->match.some || !b->match.some ? !!a->match.some - !!b->match.some : expr_compare(a->match.some, b->match.some));
        if (!order) order = (!a->match.none || !b->match.none ? !!a->match.none - !!b->match.none : expr_compare(a->match.none, b->match.none));
        return order ? order : syntax_span_compare(a->match.span, b->match.span);
    }
    case EXPR_PARSE_ID: {
        int order = slice_compare(a->parse_id.entity, b->parse_id.entity);
        if (!order) order = (a->parse_id.carrier > b->parse_id.carrier) - (a->parse_id.carrier < b->parse_id.carrier);
        if (!order) order = (!a->parse_id.expr || !b->parse_id.expr ? !!a->parse_id.expr - !!b->parse_id.expr : expr_compare(a->parse_id.expr, b->parse_id.expr));
        return order ? order : syntax_span_compare(a->parse_id.span, b->parse_id.span);
    }
    case EXPR_ENUM_VARIANT: {
        int order = slice_compare(a->enum_variant.enum_name, b->enum_variant.enum_name);
        if (!order) order = slice_compare(a->enum_variant.variant, b->enum_variant.variant);
        if (!order) order = expr_list_compare(a->enum_variant.args, b->enum_variant.args);
        return order ? order : syntax_span_compare(a->enum_variant.span, b->enum_variant.span);
    }
    case EXPR_ENUM_MATCH: {
        int order = (!a->enum_match.subject || !b->enum_match.subject ? !!a->enum_match.subject - !!b->enum_match.subject : expr_compare(a->enum_match.subject, b->enum_match.subject));
        if (!order) order = (!a->enum_match.outcome || !b->enum_match.outcome ? !!a->enum_match.outcome - !!b->enum_match.outcome : outcome_subject_compare(a->enum_match.outcome, b->enum_match.outcome));
        if (!order) order = enum_match_arm_list_compare(a->enum_match.arms, b->enum_match.arms);
        return order ? order : syntax_span_compare(a->enum_match.span, b->enum_match.span);
    }
    case EXPR_HOLE: {
        return syntax_span_compare(a->hole, b->hole);
    }
    case EXPR_OUTCOME_IS: {
        int order = (!a->outcome_is.subject || !b->outcome_is.subject ? !!a->outcome_is.subject - !!b->outcome_is.subject : expr_compare(a->outcome_is.subject, b->outcome_is.subject));
        if (!order) order = (a->outcome_is.variant > b->outcome_is.variant) - (a->outcome_is.variant < b->outcome_is.variant);
        return order ? order : syntax_span_compare(a->outcome_is.span, b->outcome_is.span);
    }
    case EXPR_ARROW: {
        int order = slice_list_compare(a->arrow.params, b->arrow.params);
        if (!order) order = (!a->arrow.body || !b->arrow.body ? !!a->arrow.body - !!b->arrow.body : expr_compare(a->arrow.body, b->arrow.body));
        return order ? order : syntax_span_compare(a->arrow.span, b->arrow.span);
    }
    case EXPR_LET: {
        int order = slice_compare(a->let.name, b->let.name);
        if (!order) order = (!a->let.value || !b->let.value ? !!a->let.value - !!b->let.value : expr_compare(a->let.value, b->let.value));
        if (!order) order = (!a->let.body || !b->let.body ? !!a->let.body - !!b->let.body : expr_compare(a->let.body, b->let.body));
        return order ? order : syntax_span_compare(a->let.span, b->let.span);
    }
    case EXPR_TYPED: {
        int order = (!a->typed.value || !b->typed.value ? !!a->typed.value - !!b->typed.value : expr_compare(a->typed.value, b->typed.value));
        if (!order) order = type_expr_compare(&a->typed.type, &b->typed.type);
        return order ? order : syntax_span_compare(a->typed.span, b->typed.span);
    }
    default:
        return 0;
    }
}
struct fn_decl fn_decl_clone(const struct fn_decl *x) {
    struct fn_decl copy = *x;
    copy.params = syntax_ast_param_list_clone(copy.params);
    copy.ret = type_expr_clone(&copy.ret);
    copy.body = expr_clone(&copy.body);
    return copy;
}
bool fn_decl_equal(const struct fn_decl *a, const struct fn_decl *b) {
    return slice_equal(a->name, b->name) && syntax_ast_param_list_equal(a->params, b->params) && type_expr_equal(&a->ret, &b->ret) && expr_equal(&a->body, &b->body) && syntax_span_equal(a->span, b->span);
}
int fn_decl_compare(const struct fn_decl *a, const struct fn_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_ast_param_list_compare(a->params, b->params);
    if (!order) order = type_expr_compare(&a->ret, &b->ret);
    if (!order) order = expr_compare(&a->body, &b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct source_line_list source_line_list_clone(struct source_line_list x) {
    struct source_line_list copy = COPY(x);
    EACH (item, copy) *item = source_line_clone(item);
    return copy;
}
bool source_line_list_equal(struct source_line_list a, struct source_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(source_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int source_line_list_compare(struct source_line_list a, struct source_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = source_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct source_decl source_decl_clone(const struct source_decl *x) {
    struct source_decl copy = *x;
    copy.params = syntax_ast_param_list_clone(copy.params);
    copy.shape = type_expr_clone(&copy.shape);
    copy.lines = source_line_list_clone(copy.lines);
    return copy;
}
bool source_decl_equal(const struct source_decl *a, const struct source_decl *b) {
    return slice_equal(a->name, b->name) && syntax_ast_param_list_equal(a->params, b->params) && a->profile == b->profile && type_expr_equal(&a->shape, &b->shape) && source_line_list_equal(a->lines, b->lines) && a->streamed == b->streamed && syntax_span_equal(a->span, b->span);
}
int source_decl_compare(const struct source_decl *a, const struct source_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_ast_param_list_compare(a->params, b->params);
    if (!order) order = (a->profile > b->profile) - (a->profile < b->profile);
    if (!order) order = type_expr_compare(&a->shape, &b->shape);
    if (!order) order = source_line_list_compare(a->lines, b->lines);
    if (!order) order = (a->streamed > b->streamed) - (a->streamed < b->streamed);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct source_word_list source_word_list_clone(struct source_word_list x) {
    struct source_word_list copy = COPY(x);
    return copy;
}
bool source_word_list_equal(struct source_word_list a, struct source_word_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(source_word_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int source_word_list_compare(struct source_word_list a, struct source_word_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = source_word_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct source_line source_line_clone(const struct source_line *x) {
    struct source_line copy = *x;
    copy.words = source_word_list_clone(copy.words);
    return copy;
}
bool source_line_equal(const struct source_line *a, const struct source_line *b) {
    return slice_equal(a->key, b->key) && source_word_list_equal(a->words, b->words) && syntax_span_equal(a->span, b->span);
}
int source_line_compare(const struct source_line *a, const struct source_line *b) {
    int order = slice_compare(a->key, b->key);
    if (!order) order = source_word_list_compare(a->words, b->words);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct use_name_list use_name_list_clone(struct use_name_list x) {
    struct use_name_list copy = COPY(x);
    return copy;
}
bool use_name_list_equal(struct use_name_list a, struct use_name_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(use_name_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int use_name_list_compare(struct use_name_list a, struct use_name_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = use_name_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct use_decl use_decl_clone(const struct use_decl *x) {
    struct use_decl copy = *x;
    copy.names = use_name_list_clone(copy.names);
    return copy;
}
bool use_decl_equal(const struct use_decl *a, const struct use_decl *b) {
    return use_name_list_equal(a->names, b->names) && slice_equal(a->path, b->path) && a->by_platform == b->by_platform && syntax_span_equal(a->span, b->span);
}
int use_decl_compare(const struct use_decl *a, const struct use_decl *b) {
    int order = use_name_list_compare(a->names, b->names);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = (a->by_platform > b->by_platform) - (a->by_platform < b->by_platform);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct use_name use_name_clone(const struct use_name *x) {
    return *x;
}
bool use_name_equal(const struct use_name *a, const struct use_name *b) {
    return slice_equal(a->name, b->name) && slice_option_equal(a->alias, b->alias) && syntax_span_equal(a->span, b->span);
}
int use_name_compare(const struct use_name *a, const struct use_name *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_option_compare(a->alias, b->alias);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct style_decl style_decl_clone(const struct style_decl *x) {
    struct style_decl copy = *x;
    copy.params = syntax_ast_param_list_clone(copy.params);
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.media = ast_attr_list_clone(copy.media);
    return copy;
}
bool style_decl_equal(const struct style_decl *a, const struct style_decl *b) {
    return slice_equal(a->name, b->name) && slice_option_equal(a->base, b->base) && syntax_ast_param_list_equal(a->params, b->params) && ast_attr_list_equal(a->attrs, b->attrs) && ast_attr_list_equal(a->media, b->media) && syntax_span_equal(a->span, b->span);
}
int style_decl_compare(const struct style_decl *a, const struct style_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_option_compare(a->base, b->base);
    if (!order) order = syntax_ast_param_list_compare(a->params, b->params);
    if (!order) order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = ast_attr_list_compare(a->media, b->media);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct keyframe_decl_list keyframe_decl_list_clone(struct keyframe_decl_list x) {
    struct keyframe_decl_list copy = COPY(x);
    EACH (item, copy) *item = keyframe_decl_clone(item);
    return copy;
}
bool keyframe_decl_list_equal(struct keyframe_decl_list a, struct keyframe_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(keyframe_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int keyframe_decl_list_compare(struct keyframe_decl_list a, struct keyframe_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = keyframe_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct keyframes_decl keyframes_decl_clone(const struct keyframes_decl *x) {
    struct keyframes_decl copy = *x;
    copy.frames = keyframe_decl_list_clone(copy.frames);
    return copy;
}
bool keyframes_decl_equal(const struct keyframes_decl *a, const struct keyframes_decl *b) {
    return slice_equal(a->name, b->name) && keyframe_decl_list_equal(a->frames, b->frames) && syntax_span_equal(a->span, b->span);
}
int keyframes_decl_compare(const struct keyframes_decl *a, const struct keyframes_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = keyframe_decl_list_compare(a->frames, b->frames);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct timeline_decl timeline_decl_clone(const struct timeline_decl *x) {
    return *x;
}
bool timeline_decl_equal(const struct timeline_decl *a, const struct timeline_decl *b) {
    return slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span);
}
int timeline_decl_compare(const struct timeline_decl *a, const struct timeline_decl *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct keyframe_decl keyframe_decl_clone(const struct keyframe_decl *x) {
    struct keyframe_decl copy = *x;
    copy.selectors = f64_list_clone(copy.selectors);
    copy.attrs = ast_attr_list_clone(copy.attrs);
    return copy;
}
bool keyframe_decl_equal(const struct keyframe_decl *a, const struct keyframe_decl *b) {
    return f64_list_equal(a->selectors, b->selectors) && ast_attr_list_equal(a->attrs, b->attrs) && syntax_span_equal(a->span, b->span);
}
int keyframe_decl_compare(const struct keyframe_decl *a, const struct keyframe_decl *b) {
    int order = f64_list_compare(a->selectors, b->selectors);
    if (!order) order = ast_attr_list_compare(a->attrs, b->attrs);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct ast_field_list ast_field_list_clone(struct ast_field_list x) {
    struct ast_field_list copy = COPY(x);
    EACH (item, copy) *item = ast_field_clone(item);
    return copy;
}
bool ast_field_list_equal(struct ast_field_list a, struct ast_field_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_field_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_field_list_compare(struct ast_field_list a, struct ast_field_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_field_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_shape_decl ast_shape_decl_clone(const struct ast_shape_decl *x) {
    struct ast_shape_decl copy = *x;
    copy.fields = ast_field_list_clone(copy.fields);
    return copy;
}
bool ast_shape_decl_equal(const struct ast_shape_decl *a, const struct ast_shape_decl *b) {
    return slice_equal(a->name, b->name) && ast_field_list_equal(a->fields, b->fields) && syntax_span_equal(a->span, b->span);
}
int ast_shape_decl_compare(const struct ast_shape_decl *a, const struct ast_shape_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = ast_field_list_compare(a->fields, b->fields);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct variant_decl_list variant_decl_list_clone(struct variant_decl_list x) {
    struct variant_decl_list copy = COPY(x);
    EACH (item, copy) *item = variant_decl_clone(item);
    return copy;
}
bool variant_decl_list_equal(struct variant_decl_list a, struct variant_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(variant_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int variant_decl_list_compare(struct variant_decl_list a, struct variant_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = variant_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_enum_decl ast_enum_decl_clone(const struct ast_enum_decl *x) {
    struct ast_enum_decl copy = *x;
    copy.variants = variant_decl_list_clone(copy.variants);
    return copy;
}
bool ast_enum_decl_equal(const struct ast_enum_decl *a, const struct ast_enum_decl *b) {
    return slice_equal(a->name, b->name) && variant_decl_list_equal(a->variants, b->variants) && syntax_span_equal(a->span, b->span);
}
int ast_enum_decl_compare(const struct ast_enum_decl *a, const struct ast_enum_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = variant_decl_list_compare(a->variants, b->variants);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct variant_decl variant_decl_clone(const struct variant_decl *x) {
    struct variant_decl copy = *x;
    copy.fields = ast_field_list_clone(copy.fields);
    return copy;
}
bool variant_decl_equal(const struct variant_decl *a, const struct variant_decl *b) {
    return slice_equal(a->name, b->name) && ast_field_list_equal(a->fields, b->fields) && syntax_span_equal(a->span, b->span);
}
int variant_decl_compare(const struct variant_decl *a, const struct variant_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = ast_field_list_compare(a->fields, b->fields);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct ast_field ast_field_clone(const struct ast_field *x) {
    struct ast_field copy = *x;
    copy.ty = type_expr_clone(&copy.ty);
    return copy;
}
bool ast_field_equal(const struct ast_field *a, const struct ast_field *b) {
    return slice_equal(a->name, b->name) && type_expr_equal(&a->ty, &b->ty) && syntax_span_equal(a->span, b->span);
}
int ast_field_compare(const struct ast_field *a, const struct ast_field *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_expr_compare(&a->ty, &b->ty);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct persist persist_clone(const struct persist *x) {
    return *x;
}
bool persist_equal(const struct persist *a, const struct persist *b) {
    return slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span);
}
int persist_compare(const struct persist *a, const struct persist *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct ast_binding ast_binding_clone(const struct ast_binding *x) {
    struct ast_binding copy = *x;
    copy.expr = expr_clone(&copy.expr);
    return copy;
}
bool ast_binding_equal(const struct ast_binding *a, const struct ast_binding *b) {
    return slice_equal(a->name, b->name) && expr_equal(&a->expr, &b->expr) && syntax_span_equal(a->span, b->span);
}
int ast_binding_compare(const struct ast_binding *a, const struct ast_binding *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = expr_compare(&a->expr, &b->expr);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct placeholder placeholder_clone(const struct placeholder *x) {
    struct placeholder copy = *x;
    copy.args = expr_list_clone(copy.args);
    return copy;
}
bool placeholder_equal(const struct placeholder *a, const struct placeholder *b) {
    return slice_equal(a->source, b->source) && expr_list_equal(a->args, b->args) && syntax_span_equal(a->span, b->span);
}
int placeholder_compare(const struct placeholder *a, const struct placeholder *b) {
    int order = slice_compare(a->source, b->source);
    if (!order) order = expr_list_compare(a->args, b->args);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct placeholder_option placeholder_option_clone(struct placeholder_option x) {
    struct placeholder_option copy = x;
    if (copy.some) copy.value = placeholder_clone(&copy.value);
    return copy;
}
bool placeholder_option_equal(struct placeholder_option a, struct placeholder_option b) {
    return a.some == b.some && (!a.some || placeholder_equal(&a.value, &b.value));
}
int placeholder_option_compare(struct placeholder_option a, struct placeholder_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return placeholder_compare(&a.value, &b.value);
}
struct expr_option expr_option_clone(struct expr_option x) {
    struct expr_option copy = x;
    if (copy.some) copy.value = expr_clone(&copy.value);
    return copy;
}
bool expr_option_equal(struct expr_option a, struct expr_option b) {
    return a.some == b.some && (!a.some || expr_equal(&a.value, &b.value));
}
int expr_option_compare(struct expr_option a, struct expr_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_compare(&a.value, &b.value);
}
struct resource_each resource_each_clone(const struct resource_each *x) {
    struct resource_each copy = *x;
    copy.list = expr_clone(&copy.list);
    copy.key = expr_option_clone(copy.key);
    return copy;
}
bool resource_each_equal(const struct resource_each *a, const struct resource_each *b) {
    return slice_equal(a->item, b->item) && expr_equal(&a->list, &b->list) && expr_option_equal(a->key, b->key) && syntax_span_equal(a->span, b->span);
}
int resource_each_compare(const struct resource_each *a, const struct resource_each *b) {
    int order = slice_compare(a->item, b->item);
    if (!order) order = expr_compare(&a->list, &b->list);
    if (!order) order = expr_option_compare(a->key, b->key);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct resource_each_option resource_each_option_clone(struct resource_each_option x) {
    struct resource_each_option copy = x;
    if (copy.some) copy.value = resource_each_clone(&copy.value);
    return copy;
}
bool resource_each_option_equal(struct resource_each_option a, struct resource_each_option b) {
    return a.some == b.some && (!a.some || resource_each_equal(&a.value, &b.value));
}
int resource_each_option_compare(struct resource_each_option a, struct resource_each_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return resource_each_compare(&a.value, &b.value);
}
struct syntax_span_list syntax_span_list_clone(struct syntax_span_list x) {
    struct syntax_span_list copy = COPY(x);
    return copy;
}
bool syntax_span_list_equal(struct syntax_span_list a, struct syntax_span_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_span_list_compare(struct syntax_span_list a, struct syntax_span_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_pages resource_pages_clone(const struct resource_pages *x) {
    struct resource_pages copy = *x;
    copy.cursor_ty = type_expr_clone(&copy.cursor_ty);
    copy.params = syntax_span_list_clone(copy.params);
    copy.next = expr_clone(&copy.next);
    return copy;
}
bool resource_pages_equal(const struct resource_pages *a, const struct resource_pages *b) {
    return slice_equal(a->cursor, b->cursor) && type_expr_equal(&a->cursor_ty, &b->cursor_ty) && slice_equal(a->page, b->page) && syntax_span_list_equal(a->params, b->params) && slice_option_equal(a->prev, b->prev) && expr_equal(&a->next, &b->next) && a->max_pages == b->max_pages && syntax_span_equal(a->span, b->span);
}
int resource_pages_compare(const struct resource_pages *a, const struct resource_pages *b) {
    int order = slice_compare(a->cursor, b->cursor);
    if (!order) order = type_expr_compare(&a->cursor_ty, &b->cursor_ty);
    if (!order) order = slice_compare(a->page, b->page);
    if (!order) order = syntax_span_list_compare(a->params, b->params);
    if (!order) order = slice_option_compare(a->prev, b->prev);
    if (!order) order = expr_compare(&a->next, &b->next);
    if (!order) order = (a->max_pages > b->max_pages) - (a->max_pages < b->max_pages);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct resource_pages_option resource_pages_option_clone(struct resource_pages_option x) {
    struct resource_pages_option copy = x;
    if (copy.some) copy.value = resource_pages_clone(&copy.value);
    return copy;
}
bool resource_pages_option_equal(struct resource_pages_option a, struct resource_pages_option b) {
    return a.some == b.some && (!a.some || resource_pages_equal(&a.value, &b.value));
}
int resource_pages_option_compare(struct resource_pages_option a, struct resource_pages_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return resource_pages_compare(&a.value, &b.value);
}
struct resource_decl resource_decl_clone(const struct resource_decl *x) {
    struct resource_decl copy = *x;
    copy.args = expr_list_clone(copy.args);
    copy.shape = type_expr_clone(&copy.shape);
    copy.placeholder = placeholder_option_clone(copy.placeholder);
    copy.each = resource_each_option_clone(copy.each);
    copy.pages = resource_pages_option_clone(copy.pages);
    copy.gate = expr_option_clone(copy.gate);
    return copy;
}
bool resource_decl_equal(const struct resource_decl *a, const struct resource_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->source, b->source) && expr_list_equal(a->args, b->args) && size_option_equal(a->identity, b->identity) && type_expr_equal(&a->shape, &b->shape) && placeholder_option_equal(a->placeholder, b->placeholder) && resource_each_option_equal(a->each, b->each) && resource_pages_option_equal(a->pages, b->pages) && a->transient == b->transient && a->keep == b->keep && expr_option_equal(a->gate, b->gate) && a->tests_idle == b->tests_idle && syntax_span_equal(a->span, b->span);
}
int resource_decl_compare(const struct resource_decl *a, const struct resource_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = expr_list_compare(a->args, b->args);
    if (!order) order = size_option_compare(a->identity, b->identity);
    if (!order) order = type_expr_compare(&a->shape, &b->shape);
    if (!order) order = placeholder_option_compare(a->placeholder, b->placeholder);
    if (!order) order = resource_each_option_compare(a->each, b->each);
    if (!order) order = resource_pages_option_compare(a->pages, b->pages);
    if (!order) order = (a->transient > b->transient) - (a->transient < b->transient);
    if (!order) order = (a->keep > b->keep) - (a->keep < b->keep);
    if (!order) order = expr_option_compare(a->gate, b->gate);
    if (!order) order = (a->tests_idle > b->tests_idle) - (a->tests_idle < b->tests_idle);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct slice_syntax_span_pair slice_syntax_span_pair_clone(const struct slice_syntax_span_pair *x) {
    return *x;
}
bool slice_syntax_span_pair_equal(const struct slice_syntax_span_pair *a, const struct slice_syntax_span_pair *b) {
    return slice_equal(a->first, b->first) && syntax_span_equal(a->second, b->second);
}
int slice_syntax_span_pair_compare(const struct slice_syntax_span_pair *a, const struct slice_syntax_span_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct slice_syntax_span_pair_option slice_syntax_span_pair_option_clone(struct slice_syntax_span_pair_option x) {
    return x;
}
bool slice_syntax_span_pair_option_equal(struct slice_syntax_span_pair_option a, struct slice_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_pair_equal(&a.value, &b.value));
}
int slice_syntax_span_pair_option_compare(struct slice_syntax_span_pair_option a, struct slice_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_pair_compare(&a.value, &b.value);
}
struct mutation_decl mutation_decl_clone(const struct mutation_decl *x) {
    struct mutation_decl copy = *x;
    copy.shape = type_expr_clone(&copy.shape);
    copy.refreshes = slice_syntax_span_pair_list_clone(copy.refreshes);
    return copy;
}
bool mutation_decl_equal(const struct mutation_decl *a, const struct mutation_decl *b) {
    return slice_equal(a->name, b->name) && type_expr_equal(&a->shape, &b->shape) && a->mode == b->mode && slice_syntax_span_pair_list_equal(a->refreshes, b->refreshes) && slice_syntax_span_pair_option_equal(a->then, b->then) && slice_syntax_span_pair_option_equal(a->failed, b->failed) && syntax_span_equal(a->span, b->span);
}
int mutation_decl_compare(const struct mutation_decl *a, const struct mutation_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_expr_compare(&a->shape, &b->shape);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = slice_syntax_span_pair_list_compare(a->refreshes, b->refreshes);
    if (!order) order = slice_syntax_span_pair_option_compare(a->then, b->then);
    if (!order) order = slice_syntax_span_pair_option_compare(a->failed, b->failed);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct type_expr_option type_expr_option_clone(struct type_expr_option x) {
    struct type_expr_option copy = x;
    if (copy.some) copy.value = type_expr_clone(&copy.value);
    return copy;
}
bool type_expr_option_equal(struct type_expr_option a, struct type_expr_option b) {
    return a.some == b.some && (!a.some || type_expr_equal(&a.value, &b.value));
}
int type_expr_option_compare(struct type_expr_option a, struct type_expr_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_expr_compare(&a.value, &b.value);
}
struct syntax_ast_param syntax_ast_param_clone(const struct syntax_ast_param *x) {
    struct syntax_ast_param copy = *x;
    copy.ty = type_expr_option_clone(copy.ty);
    return copy;
}
bool syntax_ast_param_equal(const struct syntax_ast_param *a, const struct syntax_ast_param *b) {
    return slice_equal(a->name, b->name) && type_expr_option_equal(a->ty, b->ty) && syntax_span_equal(a->span, b->span);
}
int syntax_ast_param_compare(const struct syntax_ast_param *a, const struct syntax_ast_param *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_expr_option_compare(a->ty, b->ty);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct stmt_list stmt_list_clone(struct stmt_list x) {
    struct stmt_list copy = COPY(x);
    EACH (item, copy) *item = stmt_clone(item);
    return copy;
}
bool stmt_list_equal(struct stmt_list a, struct stmt_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stmt_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stmt_list_compare(struct stmt_list a, struct stmt_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stmt_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_action ast_action_clone(const struct ast_action *x) {
    struct ast_action copy = *x;
    copy.params = syntax_ast_param_list_clone(copy.params);
    copy.requires = requires_clause_list_clone(copy.requires);
    copy.body = stmt_list_clone(copy.body);
    return copy;
}
bool ast_action_equal(const struct ast_action *a, const struct ast_action *b) {
    return slice_equal(a->name, b->name) && syntax_ast_param_list_equal(a->params, b->params) && requires_clause_list_equal(a->requires, b->requires) && stmt_list_equal(a->body, b->body) && syntax_span_equal(a->span, b->span);
}
int ast_action_compare(const struct ast_action *a, const struct ast_action *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_ast_param_list_compare(a->params, b->params);
    if (!order) order = requires_clause_list_compare(a->requires, b->requires);
    if (!order) order = stmt_list_compare(a->body, b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct effect effect_clone(const struct effect *x) {
    return *x;
}
bool effect_equal(const struct effect *a, const struct effect *b) {
    return slice_equal(a->target, b->target) && syntax_span_equal(a->span, b->span) && a->send == b->send && a->keyed == b->keyed && slice_syntax_span_pair_option_equal(a->call, b->call);
}
int effect_compare(const struct effect *a, const struct effect *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->send > b->send) - (a->send < b->send);
    if (!order) order = (a->keyed > b->keyed) - (a->keyed < b->keyed);
    return order ? order : slice_syntax_span_pair_option_compare(a->call, b->call);
}
struct slice_stmt_list_pair slice_stmt_list_pair_clone(const struct slice_stmt_list_pair *x) {
    struct slice_stmt_list_pair copy = *x;
    copy.second = stmt_list_clone(copy.second);
    return copy;
}
bool slice_stmt_list_pair_equal(const struct slice_stmt_list_pair *a, const struct slice_stmt_list_pair *b) {
    return slice_equal(a->first, b->first) && stmt_list_equal(a->second, b->second);
}
int slice_stmt_list_pair_compare(const struct slice_stmt_list_pair *a, const struct slice_stmt_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : stmt_list_compare(a->second, b->second);
}
struct stmt_match_arm_list stmt_match_arm_list_clone(struct stmt_match_arm_list x) {
    struct stmt_match_arm_list copy = COPY(x);
    EACH (item, copy) *item = stmt_match_arm_clone(item);
    return copy;
}
bool stmt_match_arm_list_equal(struct stmt_match_arm_list a, struct stmt_match_arm_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stmt_match_arm_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stmt_match_arm_list_compare(struct stmt_match_arm_list a, struct stmt_match_arm_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stmt_match_arm_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_option syntax_span_option_clone(struct syntax_span_option x) {
    return x;
}
bool syntax_span_option_equal(struct syntax_span_option a, struct syntax_span_option b) {
    return a.some == b.some && (!a.some || syntax_span_equal(a.value, b.value));
}
int syntax_span_option_compare(struct syntax_span_option a, struct syntax_span_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_compare(a.value, b.value);
}
struct stmt stmt_clone(const struct stmt *x) {
    struct stmt copy = *x;
    switch (copy.kind) {
    case STMT_LET:
        copy.let.expr = expr_clone(&copy.let.expr);
        break;
    case STMT_ASSIGN:
        copy.assign.expr = expr_clone(&copy.assign.expr);
        break;
    case STMT_COMMAND:
        copy.command.args = expr_list_clone(copy.command.args);
        break;
    case STMT_SEND:
        copy.send.args = expr_list_clone(copy.send.args);
        copy.send.key = expr_option_clone(copy.send.key);
        break;
    case STMT_IF:
        copy.if_.cond = expr_clone(&copy.if_.cond);
        copy.if_.then = stmt_list_clone(copy.if_.then);
        copy.if_.otherwise = stmt_list_clone(copy.if_.otherwise);
        break;
    case STMT_MATCH:
        copy.match.subject = expr_clone(&copy.match.subject);
        copy.match.some = slice_stmt_list_pair_clone(&copy.match.some);
        copy.match.none = stmt_list_clone(copy.match.none);
        break;
    case STMT_MATCH_ARMS:
        copy.match_arms.subject = expr_clone(&copy.match_arms.subject);
        copy.match_arms.outcome = copy.match_arms.outcome ? BOX(outcome_subject_clone(copy.match_arms.outcome)) : nullptr;
        copy.match_arms.arms = stmt_match_arm_list_clone(copy.match_arms.arms);
        break;
    case STMT_CALL:
        copy.call.args = expr_list_clone(copy.call.args);
        copy.call.body = stmt_list_clone(copy.call.body);
        break;
    default:
        break;
    }
    return copy;
}
bool stmt_equal(const struct stmt *a, const struct stmt *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STMT_LET:
        return slice_equal(a->let.name, b->let.name) && expr_equal(&a->let.expr, &b->let.expr) && syntax_span_equal(a->let.span, b->let.span);
    case STMT_ASSIGN:
        return slice_equal(a->assign.target, b->assign.target) && expr_equal(&a->assign.expr, &b->assign.expr) && syntax_span_equal(a->assign.span, b->assign.span);
    case STMT_COMMAND:
        return slice_equal(a->command.name, b->command.name) && expr_list_equal(a->command.args, b->command.args) && syntax_span_equal(a->command.span, b->command.span);
    case STMT_SEND:
        return slice_equal(a->send.target, b->send.target) && slice_equal(a->send.source, b->send.source) && expr_list_equal(a->send.args, b->send.args) && expr_option_equal(a->send.key, b->send.key) && syntax_span_equal(a->send.span, b->send.span);
    case STMT_REFRESH:
        return slice_equal(a->refresh.target, b->refresh.target) && syntax_span_equal(a->refresh.span, b->refresh.span);
    case STMT_MORE:
        return slice_equal(a->more.target, b->more.target) && syntax_span_equal(a->more.span, b->more.span);
    case STMT_RETRY:
        return slice_equal(a->retry.target, b->retry.target) && syntax_span_equal(a->retry.span, b->retry.span);
    case STMT_IF:
        return expr_equal(&a->if_.cond, &b->if_.cond) && stmt_list_equal(a->if_.then, b->if_.then) && stmt_list_equal(a->if_.otherwise, b->if_.otherwise) && syntax_span_equal(a->if_.span, b->if_.span);
    case STMT_MATCH:
        return expr_equal(&a->match.subject, &b->match.subject) && slice_stmt_list_pair_equal(&a->match.some, &b->match.some) && stmt_list_equal(a->match.none, b->match.none) && syntax_span_equal(a->match.span, b->match.span);
    case STMT_MATCH_ARMS:
        return expr_equal(&a->match_arms.subject, &b->match_arms.subject) && (a->match_arms.outcome == b->match_arms.outcome || (a->match_arms.outcome && b->match_arms.outcome && outcome_subject_equal(a->match_arms.outcome, b->match_arms.outcome))) && stmt_match_arm_list_equal(a->match_arms.arms, b->match_arms.arms) && syntax_span_equal(a->match_arms.span, b->match_arms.span);
    case STMT_CALL:
        return slice_equal(a->call.action, b->call.action) && expr_list_equal(a->call.args, b->call.args) && stmt_list_equal(a->call.body, b->call.body) && a->call.authored == b->call.authored && a->call.curried == b->call.curried && syntax_span_option_equal(a->call.binding, b->call.binding) && syntax_span_equal(a->call.span, b->call.span);
    default:
        return true;
    }
}
int stmt_compare(const struct stmt *a, const struct stmt *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STMT_LET: {
        int order = slice_compare(a->let.name, b->let.name);
        if (!order) order = expr_compare(&a->let.expr, &b->let.expr);
        return order ? order : syntax_span_compare(a->let.span, b->let.span);
    }
    case STMT_ASSIGN: {
        int order = slice_compare(a->assign.target, b->assign.target);
        if (!order) order = expr_compare(&a->assign.expr, &b->assign.expr);
        return order ? order : syntax_span_compare(a->assign.span, b->assign.span);
    }
    case STMT_COMMAND: {
        int order = slice_compare(a->command.name, b->command.name);
        if (!order) order = expr_list_compare(a->command.args, b->command.args);
        return order ? order : syntax_span_compare(a->command.span, b->command.span);
    }
    case STMT_SEND: {
        int order = slice_compare(a->send.target, b->send.target);
        if (!order) order = slice_compare(a->send.source, b->send.source);
        if (!order) order = expr_list_compare(a->send.args, b->send.args);
        if (!order) order = expr_option_compare(a->send.key, b->send.key);
        return order ? order : syntax_span_compare(a->send.span, b->send.span);
    }
    case STMT_REFRESH: {
        int order = slice_compare(a->refresh.target, b->refresh.target);
        return order ? order : syntax_span_compare(a->refresh.span, b->refresh.span);
    }
    case STMT_MORE: {
        int order = slice_compare(a->more.target, b->more.target);
        return order ? order : syntax_span_compare(a->more.span, b->more.span);
    }
    case STMT_RETRY: {
        int order = slice_compare(a->retry.target, b->retry.target);
        return order ? order : syntax_span_compare(a->retry.span, b->retry.span);
    }
    case STMT_IF: {
        int order = expr_compare(&a->if_.cond, &b->if_.cond);
        if (!order) order = stmt_list_compare(a->if_.then, b->if_.then);
        if (!order) order = stmt_list_compare(a->if_.otherwise, b->if_.otherwise);
        return order ? order : syntax_span_compare(a->if_.span, b->if_.span);
    }
    case STMT_MATCH: {
        int order = expr_compare(&a->match.subject, &b->match.subject);
        if (!order) order = slice_stmt_list_pair_compare(&a->match.some, &b->match.some);
        if (!order) order = stmt_list_compare(a->match.none, b->match.none);
        return order ? order : syntax_span_compare(a->match.span, b->match.span);
    }
    case STMT_MATCH_ARMS: {
        int order = expr_compare(&a->match_arms.subject, &b->match_arms.subject);
        if (!order) order = (!a->match_arms.outcome || !b->match_arms.outcome ? !!a->match_arms.outcome - !!b->match_arms.outcome : outcome_subject_compare(a->match_arms.outcome, b->match_arms.outcome));
        if (!order) order = stmt_match_arm_list_compare(a->match_arms.arms, b->match_arms.arms);
        return order ? order : syntax_span_compare(a->match_arms.span, b->match_arms.span);
    }
    case STMT_CALL: {
        int order = slice_compare(a->call.action, b->call.action);
        if (!order) order = expr_list_compare(a->call.args, b->call.args);
        if (!order) order = stmt_list_compare(a->call.body, b->call.body);
        if (!order) order = (a->call.authored > b->call.authored) - (a->call.authored < b->call.authored);
        if (!order) order = (a->call.curried > b->call.curried) - (a->call.curried < b->call.curried);
        if (!order) order = syntax_span_option_compare(a->call.binding, b->call.binding);
        return order ? order : syntax_span_compare(a->call.span, b->call.span);
    }
    default:
        return 0;
    }
}
struct expr_slice_syntax_span_triple expr_slice_syntax_span_triple_clone(const struct expr_slice_syntax_span_triple *x) {
    struct expr_slice_syntax_span_triple copy = *x;
    copy.first = expr_clone(&copy.first);
    return copy;
}
bool expr_slice_syntax_span_triple_equal(const struct expr_slice_syntax_span_triple *a, const struct expr_slice_syntax_span_triple *b) {
    return expr_equal(&a->first, &b->first) && slice_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int expr_slice_syntax_span_triple_compare(const struct expr_slice_syntax_span_triple *a, const struct expr_slice_syntax_span_triple *b) {
    int order = expr_compare(&a->first, &b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_expr_syntax_span_triple_list slice_expr_syntax_span_triple_list_clone(struct slice_expr_syntax_span_triple_list x) {
    struct slice_expr_syntax_span_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_expr_syntax_span_triple_clone(item);
    return copy;
}
bool slice_expr_syntax_span_triple_list_equal(struct slice_expr_syntax_span_triple_list a, struct slice_expr_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_expr_syntax_span_triple_list_compare(struct slice_expr_syntax_span_triple_list a, struct slice_expr_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct task task_clone(const struct task *x) {
    struct task copy = *x;
    copy.gate = expr_option_clone(copy.gate);
    copy.key = expr_option_clone(copy.key);
    copy.timer = expr_slice_syntax_span_triple_clone(&copy.timer);
    copy.options = slice_expr_syntax_span_triple_list_clone(copy.options);
    return copy;
}
bool task_equal(const struct task *a, const struct task *b) {
    return slice_equal(a->name, b->name) && a->kind == b->kind && expr_option_equal(a->gate, b->gate) && expr_option_equal(a->key, b->key) && expr_slice_syntax_span_triple_equal(&a->timer, &b->timer) && slice_expr_syntax_span_triple_list_equal(a->options, b->options) && syntax_span_equal(a->span, b->span);
}
int task_compare(const struct task *a, const struct task *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = expr_option_compare(a->gate, b->gate);
    if (!order) order = expr_option_compare(a->key, b->key);
    if (!order) order = expr_slice_syntax_span_triple_compare(&a->timer, &b->timer);
    if (!order) order = slice_expr_syntax_span_triple_list_compare(a->options, b->options);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct slice_ast_node_list_pair slice_ast_node_list_pair_clone(const struct slice_ast_node_list_pair *x) {
    struct slice_ast_node_list_pair copy = *x;
    copy.second = ast_node_list_clone(copy.second);
    return copy;
}
bool slice_ast_node_list_pair_equal(const struct slice_ast_node_list_pair *a, const struct slice_ast_node_list_pair *b) {
    return slice_equal(a->first, b->first) && ast_node_list_equal(a->second, b->second);
}
int slice_ast_node_list_pair_compare(const struct slice_ast_node_list_pair *a, const struct slice_ast_node_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : ast_node_list_compare(a->second, b->second);
}
struct view_match_arm_list view_match_arm_list_clone(struct view_match_arm_list x) {
    struct view_match_arm_list copy = COPY(x);
    EACH (item, copy) *item = view_match_arm_clone(item);
    return copy;
}
bool view_match_arm_list_equal(struct view_match_arm_list a, struct view_match_arm_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_match_arm_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int view_match_arm_list_compare(struct view_match_arm_list a, struct view_match_arm_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_match_arm_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node ast_node_clone(const struct ast_node *x) {
    struct ast_node copy = *x;
    switch (copy.kind) {
    case AST_NODE_ELEMENT:
        copy.element.positional = expr_list_clone(copy.element.positional);
        copy.element.attrs = ast_attr_list_clone(copy.element.attrs);
        copy.element.children = ast_node_list_clone(copy.element.children);
        break;
    case AST_NODE_USE:
        copy.use.args = ast_attr_list_clone(copy.use.args);
        copy.use.children = ast_node_list_clone(copy.use.children);
        break;
    case AST_NODE_WHEN:
        copy.when.cond = expr_clone(&copy.when.cond);
        copy.when.then = ast_node_list_clone(copy.when.then);
        copy.when.otherwise = ast_node_list_clone(copy.when.otherwise);
        break;
    case AST_NODE_EACH:
        copy.each.list = expr_clone(&copy.each.list);
        copy.each.key = expr_clone(&copy.each.key);
        copy.each.body = ast_node_list_clone(copy.each.body);
        break;
    case AST_NODE_MATCH:
        copy.match.subject = expr_clone(&copy.match.subject);
        copy.match.some = slice_ast_node_list_pair_clone(&copy.match.some);
        copy.match.none = ast_node_list_clone(copy.match.none);
        break;
    case AST_NODE_MATCH_ARMS:
        copy.match_arms.subject = expr_clone(&copy.match_arms.subject);
        copy.match_arms.outcome = copy.match_arms.outcome ? BOX(outcome_subject_clone(copy.match_arms.outcome)) : nullptr;
        copy.match_arms.arms = view_match_arm_list_clone(copy.match_arms.arms);
        break;
    case AST_NODE_LET:
        copy.let.value = expr_clone(&copy.let.value);
        copy.let.body = ast_node_list_clone(copy.let.body);
        break;
    case AST_NODE_WITH_STYLE:
        copy.with_style.attrs = ast_attr_list_clone(copy.with_style.attrs);
        copy.with_style.body = ast_node_list_clone(copy.with_style.body);
        break;
    case AST_NODE_SECTION:
        copy.section.attrs = ast_attr_list_clone(copy.section.attrs);
        copy.section.when = expr_option_clone(copy.section.when);
        copy.section.body = ast_node_list_clone(copy.section.body);
        break;
    default:
        break;
    }
    return copy;
}
bool ast_node_equal(const struct ast_node *a, const struct ast_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case AST_NODE_ELEMENT:
        return slice_equal(a->element.tag, b->element.tag) && expr_list_equal(a->element.positional, b->element.positional) && ast_attr_list_equal(a->element.attrs, b->element.attrs) && ast_node_list_equal(a->element.children, b->element.children) && syntax_span_equal(a->element.span, b->element.span) && a->element.instance == b->element.instance;
    case AST_NODE_USE:
        return slice_equal(a->use.name, b->use.name) && ast_attr_list_equal(a->use.args, b->use.args) && ast_node_list_equal(a->use.children, b->use.children) && syntax_span_equal(a->use.span, b->use.span);
    case AST_NODE_CHILDREN:
        return syntax_span_equal(a->children.span, b->children.span);
    case AST_NODE_WHEN:
        return a->when.tag == b->when.tag && expr_equal(&a->when.cond, &b->when.cond) && ast_node_list_equal(a->when.then, b->when.then) && ast_node_list_equal(a->when.otherwise, b->when.otherwise) && syntax_span_equal(a->when.span, b->when.span);
    case AST_NODE_EACH:
        return a->each.tag == b->each.tag && slice_equal(a->each.var, b->each.var) && slice_option_equal(a->each.index, b->each.index) && expr_equal(&a->each.list, &b->each.list) && expr_equal(&a->each.key, &b->each.key) && ast_node_list_equal(a->each.body, b->each.body) && syntax_span_equal(a->each.span, b->each.span);
    case AST_NODE_MATCH:
        return a->match.tag == b->match.tag && expr_equal(&a->match.subject, &b->match.subject) && slice_ast_node_list_pair_equal(&a->match.some, &b->match.some) && ast_node_list_equal(a->match.none, b->match.none) && syntax_span_equal(a->match.span, b->match.span);
    case AST_NODE_MATCH_ARMS:
        return a->match_arms.tag == b->match_arms.tag && expr_equal(&a->match_arms.subject, &b->match_arms.subject) && (a->match_arms.outcome == b->match_arms.outcome || (a->match_arms.outcome && b->match_arms.outcome && outcome_subject_equal(a->match_arms.outcome, b->match_arms.outcome))) && view_match_arm_list_equal(a->match_arms.arms, b->match_arms.arms) && syntax_span_equal(a->match_arms.span, b->match_arms.span);
    case AST_NODE_EMPTY:
        return syntax_span_equal(a->empty, b->empty);
    case AST_NODE_HOLE:
        return syntax_span_equal(a->hole, b->hole);
    case AST_NODE_LET:
        return slice_equal(a->let.name, b->let.name) && expr_equal(&a->let.value, &b->let.value) && ast_node_list_equal(a->let.body, b->let.body) && syntax_span_equal(a->let.span, b->let.span);
    case AST_NODE_WITH_STYLE:
        return ast_attr_list_equal(a->with_style.attrs, b->with_style.attrs) && ast_node_list_equal(a->with_style.body, b->with_style.body) && syntax_span_equal(a->with_style.span, b->with_style.span);
    case AST_NODE_SECTION:
        return slice_equal(a->section.name, b->section.name) && ast_attr_list_equal(a->section.attrs, b->section.attrs) && expr_option_equal(a->section.when, b->section.when) && ast_node_list_equal(a->section.body, b->section.body) && syntax_span_equal(a->section.span, b->section.span);
    case AST_NODE_SLOT:
        return slice_option_equal(a->slot.name, b->slot.name) && syntax_span_equal(a->slot.span, b->slot.span);
    default:
        return true;
    }
}
int ast_node_compare(const struct ast_node *a, const struct ast_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case AST_NODE_ELEMENT: {
        int order = slice_compare(a->element.tag, b->element.tag);
        if (!order) order = expr_list_compare(a->element.positional, b->element.positional);
        if (!order) order = ast_attr_list_compare(a->element.attrs, b->element.attrs);
        if (!order) order = ast_node_list_compare(a->element.children, b->element.children);
        if (!order) order = syntax_span_compare(a->element.span, b->element.span);
        return order ? order : (a->element.instance > b->element.instance) - (a->element.instance < b->element.instance);
    }
    case AST_NODE_USE: {
        int order = slice_compare(a->use.name, b->use.name);
        if (!order) order = ast_attr_list_compare(a->use.args, b->use.args);
        if (!order) order = ast_node_list_compare(a->use.children, b->use.children);
        return order ? order : syntax_span_compare(a->use.span, b->use.span);
    }
    case AST_NODE_CHILDREN: {
        return syntax_span_compare(a->children.span, b->children.span);
    }
    case AST_NODE_WHEN: {
        int order = (a->when.tag > b->when.tag) - (a->when.tag < b->when.tag);
        if (!order) order = expr_compare(&a->when.cond, &b->when.cond);
        if (!order) order = ast_node_list_compare(a->when.then, b->when.then);
        if (!order) order = ast_node_list_compare(a->when.otherwise, b->when.otherwise);
        return order ? order : syntax_span_compare(a->when.span, b->when.span);
    }
    case AST_NODE_EACH: {
        int order = (a->each.tag > b->each.tag) - (a->each.tag < b->each.tag);
        if (!order) order = slice_compare(a->each.var, b->each.var);
        if (!order) order = slice_option_compare(a->each.index, b->each.index);
        if (!order) order = expr_compare(&a->each.list, &b->each.list);
        if (!order) order = expr_compare(&a->each.key, &b->each.key);
        if (!order) order = ast_node_list_compare(a->each.body, b->each.body);
        return order ? order : syntax_span_compare(a->each.span, b->each.span);
    }
    case AST_NODE_MATCH: {
        int order = (a->match.tag > b->match.tag) - (a->match.tag < b->match.tag);
        if (!order) order = expr_compare(&a->match.subject, &b->match.subject);
        if (!order) order = slice_ast_node_list_pair_compare(&a->match.some, &b->match.some);
        if (!order) order = ast_node_list_compare(a->match.none, b->match.none);
        return order ? order : syntax_span_compare(a->match.span, b->match.span);
    }
    case AST_NODE_MATCH_ARMS: {
        int order = (a->match_arms.tag > b->match_arms.tag) - (a->match_arms.tag < b->match_arms.tag);
        if (!order) order = expr_compare(&a->match_arms.subject, &b->match_arms.subject);
        if (!order) order = (!a->match_arms.outcome || !b->match_arms.outcome ? !!a->match_arms.outcome - !!b->match_arms.outcome : outcome_subject_compare(a->match_arms.outcome, b->match_arms.outcome));
        if (!order) order = view_match_arm_list_compare(a->match_arms.arms, b->match_arms.arms);
        return order ? order : syntax_span_compare(a->match_arms.span, b->match_arms.span);
    }
    case AST_NODE_EMPTY: {
        return syntax_span_compare(a->empty, b->empty);
    }
    case AST_NODE_HOLE: {
        return syntax_span_compare(a->hole, b->hole);
    }
    case AST_NODE_LET: {
        int order = slice_compare(a->let.name, b->let.name);
        if (!order) order = expr_compare(&a->let.value, &b->let.value);
        if (!order) order = ast_node_list_compare(a->let.body, b->let.body);
        return order ? order : syntax_span_compare(a->let.span, b->let.span);
    }
    case AST_NODE_WITH_STYLE: {
        int order = ast_attr_list_compare(a->with_style.attrs, b->with_style.attrs);
        if (!order) order = ast_node_list_compare(a->with_style.body, b->with_style.body);
        return order ? order : syntax_span_compare(a->with_style.span, b->with_style.span);
    }
    case AST_NODE_SECTION: {
        int order = slice_compare(a->section.name, b->section.name);
        if (!order) order = ast_attr_list_compare(a->section.attrs, b->section.attrs);
        if (!order) order = expr_option_compare(a->section.when, b->section.when);
        if (!order) order = ast_node_list_compare(a->section.body, b->section.body);
        return order ? order : syntax_span_compare(a->section.span, b->section.span);
    }
    case AST_NODE_SLOT: {
        int order = slice_option_compare(a->slot.name, b->slot.name);
        return order ? order : syntax_span_compare(a->slot.span, b->slot.span);
    }
    default:
        return 0;
    }
}
struct ast_attr ast_attr_clone(const struct ast_attr *x) {
    struct ast_attr copy = *x;
    copy.value = expr_clone(&copy.value);
    return copy;
}
bool ast_attr_equal(const struct ast_attr *a, const struct ast_attr *b) {
    return slice_equal(a->name, b->name) && expr_equal(&a->value, &b->value) && syntax_span_equal(a->span, b->span) && a->written == b->written;
}
int ast_attr_compare(const struct ast_attr *a, const struct ast_attr *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = expr_compare(&a->value, &b->value);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : (a->written > b->written) - (a->written < b->written);
}
struct collection_decl_list collection_decl_list_clone(struct collection_decl_list x) {
    struct collection_decl_list copy = COPY(x);
    EACH (item, copy) *item = collection_decl_clone(item);
    return copy;
}
bool collection_decl_list_equal(struct collection_decl_list a, struct collection_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(collection_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int collection_decl_list_compare(struct collection_decl_list a, struct collection_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = collection_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_collection_write_map syntax_span_collection_write_map_clone(struct syntax_span_collection_write_map x) {
    struct syntax_span_collection_write_map copy = COPY(x);
    return copy;
}
bool syntax_span_collection_write_map_equal(struct syntax_span_collection_write_map a, struct syntax_span_collection_write_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && collection_write_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_collection_write_map_compare(struct syntax_span_collection_write_map a, struct syntax_span_collection_write_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = collection_write_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct collection_syntax collection_syntax_clone(const struct collection_syntax *x) {
    struct collection_syntax copy = *x;
    copy.declarations = collection_decl_list_clone(copy.declarations);
    copy.writes = syntax_span_collection_write_map_clone(copy.writes);
    copy.reads = syntax_span_list_clone(copy.reads);
    return copy;
}
bool collection_syntax_equal(const struct collection_syntax *a, const struct collection_syntax *b) {
    return collection_decl_list_equal(a->declarations, b->declarations) && syntax_span_collection_write_map_equal(a->writes, b->writes) && syntax_span_list_equal(a->reads, b->reads);
}
int collection_syntax_compare(const struct collection_syntax *a, const struct collection_syntax *b) {
    int order = collection_decl_list_compare(a->declarations, b->declarations);
    if (!order) order = syntax_span_collection_write_map_compare(a->writes, b->writes);
    return order ? order : syntax_span_list_compare(a->reads, b->reads);
}
struct source_word source_word_clone(const struct source_word *x) {
    return *x;
}
bool source_word_equal(const struct source_word *a, const struct source_word *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SOURCE_WORD_BARE:
        return slice_equal(a->bare, b->bare);
    case SOURCE_WORD_QUOTED:
        return slice_equal(a->quoted, b->quoted);
    case SOURCE_WORD_NUMBER:
        return slice_equal(a->number, b->number);
    case SOURCE_WORD_API_BASE:
        return slice_equal(a->api_base, b->api_base);
    default:
        return true;
    }
}
int source_word_compare(const struct source_word *a, const struct source_word *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SOURCE_WORD_BARE: {
        return slice_compare(a->bare, b->bare);
    }
    case SOURCE_WORD_QUOTED: {
        return slice_compare(a->quoted, b->quoted);
    }
    case SOURCE_WORD_NUMBER: {
        return slice_compare(a->number, b->number);
    }
    case SOURCE_WORD_API_BASE: {
        return slice_compare(a->api_base, b->api_base);
    }
    default:
        return 0;
    }
}
struct served_from served_from_clone(const struct served_from *x) {
    struct served_from copy = *x;
    copy.arguments = expr_list_clone(copy.arguments);
    return copy;
}
bool served_from_equal(const struct served_from *a, const struct served_from *b) {
    return slice_equal(a->source, b->source) && syntax_span_equal(a->span, b->span) && expr_list_equal(a->arguments, b->arguments);
}
int served_from_compare(const struct served_from *a, const struct served_from *b) {
    int order = slice_compare(a->source, b->source);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : expr_list_compare(a->arguments, b->arguments);
}
struct collection_field_path collection_field_path_clone(const struct collection_field_path *x) {
    return *x;
}
bool collection_field_path_equal(const struct collection_field_path *a, const struct collection_field_path *b) {
    return slice_equal(a->field, b->field) && syntax_span_equal(a->field_span, b->field_span) && slice_equal(a->pointer, b->pointer) && syntax_span_equal(a->pointer_span, b->pointer_span);
}
int collection_field_path_compare(const struct collection_field_path *a, const struct collection_field_path *b) {
    int order = slice_compare(a->field, b->field);
    if (!order) order = syntax_span_compare(a->field_span, b->field_span);
    if (!order) order = slice_compare(a->pointer, b->pointer);
    return order ? order : syntax_span_compare(a->pointer_span, b->pointer_span);
}
struct collection_partition collection_partition_clone(struct collection_partition x) {
    return x;
}
bool collection_partition_equal(struct collection_partition a, struct collection_partition b) {
    return syntax_span_equal(a.span, b.span);
}
int collection_partition_compare(struct collection_partition a, struct collection_partition b) {
    return syntax_span_compare(a.span, b.span);
}
struct served_from_option served_from_option_clone(struct served_from_option x) {
    struct served_from_option copy = x;
    if (copy.some) copy.value = served_from_clone(&copy.value);
    return copy;
}
bool served_from_option_equal(struct served_from_option a, struct served_from_option b) {
    return a.some == b.some && (!a.some || served_from_equal(&a.value, &b.value));
}
int served_from_option_compare(struct served_from_option a, struct served_from_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return served_from_compare(&a.value, &b.value);
}
struct collection_partition_option collection_partition_option_clone(struct collection_partition_option x) {
    return x;
}
bool collection_partition_option_equal(struct collection_partition_option a, struct collection_partition_option b) {
    return a.some == b.some && (!a.some || collection_partition_equal(a.value, b.value));
}
int collection_partition_option_compare(struct collection_partition_option a, struct collection_partition_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return collection_partition_compare(a.value, b.value);
}
struct collection_field_path_list collection_field_path_list_clone(struct collection_field_path_list x) {
    struct collection_field_path_list copy = COPY(x);
    return copy;
}
bool collection_field_path_list_equal(struct collection_field_path_list a, struct collection_field_path_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(collection_field_path_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int collection_field_path_list_compare(struct collection_field_path_list a, struct collection_field_path_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = collection_field_path_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct collection_decl collection_decl_clone(const struct collection_decl *x) {
    struct collection_decl copy = *x;
    copy.served = served_from_option_clone(copy.served);
    copy.field_paths = collection_field_path_list_clone(copy.field_paths);
    return copy;
}
bool collection_decl_equal(const struct collection_decl *a, const struct collection_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->shape, b->shape) && syntax_span_equal(a->shape_span, b->shape_span) && slice_equal(a->key, b->key) && syntax_span_equal(a->key_kw_span, b->key_kw_span) && slice_syntax_span_pair_option_equal(a->second_key, b->second_key) && slice_equal(a->order, b->order) && a->descending == b->descending && a->order_served == b->order_served && syntax_span_equal(a->order_span, b->order_span) && syntax_span_equal(a->span, b->span) && syntax_span_equal(a->origin_span, b->origin_span) && served_from_option_equal(a->served, b->served) && collection_partition_option_equal(a->partition, b->partition) && syntax_span_equal(a->key_span, b->key_span) && collection_field_path_list_equal(a->field_paths, b->field_paths);
}
int collection_decl_compare(const struct collection_decl *a, const struct collection_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->shape, b->shape);
    if (!order) order = syntax_span_compare(a->shape_span, b->shape_span);
    if (!order) order = slice_compare(a->key, b->key);
    if (!order) order = syntax_span_compare(a->key_kw_span, b->key_kw_span);
    if (!order) order = slice_syntax_span_pair_option_compare(a->second_key, b->second_key);
    if (!order) order = slice_compare(a->order, b->order);
    if (!order) order = (a->descending > b->descending) - (a->descending < b->descending);
    if (!order) order = (a->order_served > b->order_served) - (a->order_served < b->order_served);
    if (!order) order = syntax_span_compare(a->order_span, b->order_span);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = syntax_span_compare(a->origin_span, b->origin_span);
    if (!order) order = served_from_option_compare(a->served, b->served);
    if (!order) order = collection_partition_option_compare(a->partition, b->partition);
    if (!order) order = syntax_span_compare(a->key_span, b->key_span);
    return order ? order : collection_field_path_list_compare(a->field_paths, b->field_paths);
}
struct collection_write collection_write_clone(const struct collection_write *x) {
    return *x;
}
bool collection_write_equal(const struct collection_write *a, const struct collection_write *b) {
    return syntax_span_equal(a->action, b->action) && slice_equal(a->target, b->target) && syntax_span_equal(a->target_span, b->target_span) && a->op == b->op && syntax_span_equal(a->op_span, b->op_span) && slice_syntax_span_pair_option_equal(a->result, b->result);
}
int collection_write_compare(const struct collection_write *a, const struct collection_write *b) {
    int order = syntax_span_compare(a->action, b->action);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = syntax_span_compare(a->target_span, b->target_span);
    if (!order) order = (a->op > b->op) - (a->op < b->op);
    if (!order) order = syntax_span_compare(a->op_span, b->op_span);
    return order ? order : slice_syntax_span_pair_option_compare(a->result, b->result);
}
struct property_kind property_kind_clone(const struct property_kind *x) {
    return *x;
}
bool property_kind_equal(const struct property_kind *a, const struct property_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPERTY_KIND_AFTER:
        return slice_equal(a->after, b->after);
    default:
        return true;
    }
}
int property_kind_compare(const struct property_kind *a, const struct property_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPERTY_KIND_AFTER: {
        return slice_compare(a->after, b->after);
    }
    default:
        return 0;
    }
}
struct property_line_list property_line_list_clone(struct property_line_list x) {
    struct property_line_list copy = COPY(x);
    EACH (item, copy) *item = property_line_clone(item);
    return copy;
}
bool property_line_list_equal(struct property_line_list a, struct property_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(property_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int property_line_list_compare(struct property_line_list a, struct property_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = property_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct property_decl property_decl_clone(const struct property_decl *x) {
    struct property_decl copy = *x;
    copy.lines = property_line_list_clone(copy.lines);
    return copy;
}
bool property_decl_equal(const struct property_decl *a, const struct property_decl *b) {
    return syntax_span_equal(a->span, b->span) && property_kind_equal(&a->kind, &b->kind) && slice_equal(a->name, b->name) && property_line_list_equal(a->lines, b->lines);
}
int property_decl_compare(const struct property_decl *a, const struct property_decl *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = property_kind_compare(&a->kind, &b->kind);
    if (!order) order = slice_compare(a->name, b->name);
    return order ? order : property_line_list_compare(a->lines, b->lines);
}
struct property_value property_value_clone(const struct property_value *x) {
    return *x;
}
bool property_value_equal(const struct property_value *a, const struct property_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPERTY_VALUE_NUMBER:
        return a->number == b->number;
    case PROPERTY_VALUE_STRING:
        return slice_equal(a->string, b->string);
    case PROPERTY_VALUE_BOOL:
        return a->bool_ == b->bool_;
    default:
        return true;
    }
}
int property_value_compare(const struct property_value *a, const struct property_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPERTY_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case PROPERTY_VALUE_STRING: {
        return slice_compare(a->string, b->string);
    }
    case PROPERTY_VALUE_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    default:
        return 0;
    }
}
struct property_value_list property_value_list_clone(struct property_value_list x) {
    struct property_value_list copy = COPY(x);
    return copy;
}
bool property_value_list_equal(struct property_value_list a, struct property_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(property_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int property_value_list_compare(struct property_value_list a, struct property_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = property_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct property_test property_test_clone(const struct property_test *x) {
    struct property_test copy = *x;
    switch (copy.kind) {
    case PROPERTY_TEST_IN:
        copy.in = property_value_list_clone(copy.in);
        break;
    default:
        break;
    }
    return copy;
}
bool property_test_equal(const struct property_test *a, const struct property_test *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPERTY_TEST_EQUAL:
        return property_value_equal(&a->equal, &b->equal);
    case PROPERTY_TEST_ADD:
        return a->add == b->add;
    case PROPERTY_TEST_SUBTRACT:
        return a->subtract == b->subtract;
    case PROPERTY_TEST_IN:
        return property_value_list_equal(a->in, b->in);
    case PROPERTY_TEST_AT_LEAST:
        return a->at_least == b->at_least;
    case PROPERTY_TEST_AT_MOST:
        return a->at_most == b->at_most;
    case PROPERTY_TEST_STAYS:
        return property_value_equal(&a->stays, &b->stays);
    default:
        return true;
    }
}
int property_test_compare(const struct property_test *a, const struct property_test *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPERTY_TEST_EQUAL: {
        return property_value_compare(&a->equal, &b->equal);
    }
    case PROPERTY_TEST_ADD: {
        return (a->add > b->add) - (a->add < b->add);
    }
    case PROPERTY_TEST_SUBTRACT: {
        return (a->subtract > b->subtract) - (a->subtract < b->subtract);
    }
    case PROPERTY_TEST_IN: {
        return property_value_list_compare(a->in, b->in);
    }
    case PROPERTY_TEST_AT_LEAST: {
        return (a->at_least > b->at_least) - (a->at_least < b->at_least);
    }
    case PROPERTY_TEST_AT_MOST: {
        return (a->at_most > b->at_most) - (a->at_most < b->at_most);
    }
    case PROPERTY_TEST_STAYS: {
        return property_value_compare(&a->stays, &b->stays);
    }
    default:
        return 0;
    }
}
struct property_form property_form_clone(const struct property_form *x) {
    struct property_form copy = *x;
    switch (copy.kind) {
    case PROPERTY_FORM_HOLD:
        copy.hold.test = property_test_clone(&copy.hold.test);
        break;
    case PROPERTY_FORM_EXPR:
        copy.expr = expr_clone(&copy.expr);
        break;
    case PROPERTY_FORM_ONLY_WRITES:
        copy.only_writes = slice_list_clone(copy.only_writes);
        break;
    case PROPERTY_FORM_COMMAND:
        copy.command.args = property_value_list_clone(copy.command.args);
        break;
    default:
        break;
    }
    return copy;
}
bool property_form_equal(const struct property_form *a, const struct property_form *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPERTY_FORM_HOLD:
        return slice_equal(a->hold.name, b->hold.name) && property_test_equal(&a->hold.test, &b->hold.test);
    case PROPERTY_FORM_EXPR:
        return expr_equal(&a->expr, &b->expr);
    case PROPERTY_FORM_ONLY_WRITES:
        return slice_list_equal(a->only_writes, b->only_writes);
    case PROPERTY_FORM_COMMAND:
        return slice_equal(a->command.name, b->command.name) && property_value_list_equal(a->command.args, b->command.args);
    default:
        return true;
    }
}
int property_form_compare(const struct property_form *a, const struct property_form *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPERTY_FORM_HOLD: {
        int order = slice_compare(a->hold.name, b->hold.name);
        return order ? order : property_test_compare(&a->hold.test, &b->hold.test);
    }
    case PROPERTY_FORM_EXPR: {
        return expr_compare(&a->expr, &b->expr);
    }
    case PROPERTY_FORM_ONLY_WRITES: {
        return slice_list_compare(a->only_writes, b->only_writes);
    }
    case PROPERTY_FORM_COMMAND: {
        int order = slice_compare(a->command.name, b->command.name);
        return order ? order : property_value_list_compare(a->command.args, b->command.args);
    }
    default:
        return 0;
    }
}
struct property_line property_line_clone(const struct property_line *x) {
    struct property_line copy = *x;
    copy.form = property_form_clone(&copy.form);
    return copy;
}
bool property_line_equal(const struct property_line *a, const struct property_line *b) {
    return syntax_span_equal(a->span, b->span) && property_form_equal(&a->form, &b->form);
}
int property_line_compare(const struct property_line *a, const struct property_line *b) {
    int order = syntax_span_compare(a->span, b->span);
    return order ? order : property_form_compare(&a->form, &b->form);
}
struct requires_clause requires_clause_clone(const struct requires_clause *x) {
    struct requires_clause copy = *x;
    copy.expr = expr_clone(&copy.expr);
    return copy;
}
bool requires_clause_equal(const struct requires_clause *a, const struct requires_clause *b) {
    return expr_equal(&a->expr, &b->expr) && syntax_span_equal(a->span, b->span);
}
int requires_clause_compare(const struct requires_clause *a, const struct requires_clause *b) {
    int order = expr_compare(&a->expr, &b->expr);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct template_part template_part_clone(const struct template_part *x) {
    struct template_part copy = *x;
    switch (copy.kind) {
    case TEMPLATE_PART_EXPR:
        copy.expr = expr_clone(&copy.expr);
        break;
    default:
        break;
    }
    return copy;
}
bool template_part_equal(const struct template_part *a, const struct template_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TEMPLATE_PART_TEXT:
        return slice_equal(a->text, b->text);
    case TEMPLATE_PART_EXPR:
        return expr_equal(&a->expr, &b->expr);
    default:
        return true;
    }
}
int template_part_compare(const struct template_part *a, const struct template_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TEMPLATE_PART_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case TEMPLATE_PART_EXPR: {
        return expr_compare(&a->expr, &b->expr);
    }
    default:
        return 0;
    }
}
struct field_literal field_literal_clone(const struct field_literal *x) {
    return *x;
}
bool field_literal_equal(const struct field_literal *a, const struct field_literal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FIELD_LITERAL_BOOL:
        return a->bool_ == b->bool_;
    case FIELD_LITERAL_NUMBER:
        return a->number.first == b->number.first && slice_equal(a->number.second, b->number.second);
    case FIELD_LITERAL_STRING:
        return slice_equal(a->string, b->string);
    default:
        return true;
    }
}
int field_literal_compare(const struct field_literal *a, const struct field_literal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FIELD_LITERAL_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case FIELD_LITERAL_NUMBER: {
        int order = (a->number.first > b->number.first) - (a->number.first < b->number.first);
        return order ? order : slice_compare(a->number.second, b->number.second);
    }
    case FIELD_LITERAL_STRING: {
        return slice_compare(a->string, b->string);
    }
    default:
        return 0;
    }
}
struct field_default field_default_clone(const struct field_default *x) {
    return *x;
}
bool field_default_equal(const struct field_default *a, const struct field_default *b) {
    return field_literal_equal(&a->literal, &b->literal) && a->optional == b->optional && syntax_span_equal(a->span, b->span);
}
int field_default_compare(const struct field_default *a, const struct field_default *b) {
    int order = field_literal_compare(&a->literal, &b->literal);
    if (!order) order = (a->optional > b->optional) - (a->optional < b->optional);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct outcome_subject outcome_subject_clone(const struct outcome_subject *x) {
    struct outcome_subject copy = *x;
    copy.gate = copy.gate ? BOX(expr_clone(copy.gate)) : nullptr;
    return copy;
}
bool outcome_subject_equal(const struct outcome_subject *a, const struct outcome_subject *b) {
    return slice_equal(a->name, b->name) && a->is_mutation == b->is_mutation && (a->gate == b->gate || (a->gate && b->gate && expr_equal(a->gate, b->gate)));
}
int outcome_subject_compare(const struct outcome_subject *a, const struct outcome_subject *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->is_mutation > b->is_mutation) - (a->is_mutation < b->is_mutation);
    return order ? order : (!a->gate || !b->gate ? !!a->gate - !!b->gate : expr_compare(a->gate, b->gate));
}
struct match_pattern match_pattern_clone(const struct match_pattern *x) {
    struct match_pattern copy = *x;
    switch (copy.kind) {
    case MATCH_PATTERN_VARIANT:
        copy.variant.bindings = slice_list_clone(copy.variant.bindings);
        break;
    case MATCH_PATTERN_STR_LITS:
        copy.str_lits = slice_list_clone(copy.str_lits);
        break;
    default:
        break;
    }
    return copy;
}
bool match_pattern_equal(const struct match_pattern *a, const struct match_pattern *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MATCH_PATTERN_VARIANT:
        return slice_option_equal(a->variant.qualifier, b->variant.qualifier) && slice_equal(a->variant.variant, b->variant.variant) && slice_list_equal(a->variant.bindings, b->variant.bindings);
    case MATCH_PATTERN_STR_LITS:
        return slice_list_equal(a->str_lits, b->str_lits);
    default:
        return true;
    }
}
int match_pattern_compare(const struct match_pattern *a, const struct match_pattern *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MATCH_PATTERN_VARIANT: {
        int order = slice_option_compare(a->variant.qualifier, b->variant.qualifier);
        if (!order) order = slice_compare(a->variant.variant, b->variant.variant);
        return order ? order : slice_list_compare(a->variant.bindings, b->variant.bindings);
    }
    case MATCH_PATTERN_STR_LITS: {
        return slice_list_compare(a->str_lits, b->str_lits);
    }
    default:
        return 0;
    }
}
struct enum_match_arm enum_match_arm_clone(const struct enum_match_arm *x) {
    struct enum_match_arm copy = *x;
    copy.pattern = match_pattern_clone(&copy.pattern);
    copy.body = expr_clone(&copy.body);
    return copy;
}
bool enum_match_arm_equal(const struct enum_match_arm *a, const struct enum_match_arm *b) {
    return match_pattern_equal(&a->pattern, &b->pattern) && expr_equal(&a->body, &b->body) && syntax_span_equal(a->span, b->span);
}
int enum_match_arm_compare(const struct enum_match_arm *a, const struct enum_match_arm *b) {
    int order = match_pattern_compare(&a->pattern, &b->pattern);
    if (!order) order = expr_compare(&a->body, &b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct view_match_arm view_match_arm_clone(const struct view_match_arm *x) {
    struct view_match_arm copy = *x;
    copy.pattern = match_pattern_clone(&copy.pattern);
    copy.body = ast_node_list_clone(copy.body);
    return copy;
}
bool view_match_arm_equal(const struct view_match_arm *a, const struct view_match_arm *b) {
    return match_pattern_equal(&a->pattern, &b->pattern) && ast_node_list_equal(a->body, b->body) && syntax_span_equal(a->span, b->span);
}
int view_match_arm_compare(const struct view_match_arm *a, const struct view_match_arm *b) {
    int order = match_pattern_compare(&a->pattern, &b->pattern);
    if (!order) order = ast_node_list_compare(a->body, b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct stmt_match_arm stmt_match_arm_clone(const struct stmt_match_arm *x) {
    struct stmt_match_arm copy = *x;
    copy.pattern = match_pattern_clone(&copy.pattern);
    copy.body = stmt_list_clone(copy.body);
    return copy;
}
bool stmt_match_arm_equal(const struct stmt_match_arm *a, const struct stmt_match_arm *b) {
    return match_pattern_equal(&a->pattern, &b->pattern) && stmt_list_equal(a->body, b->body) && syntax_span_equal(a->span, b->span);
}
int stmt_match_arm_compare(const struct stmt_match_arm *a, const struct stmt_match_arm *b) {
    int order = match_pattern_compare(&a->pattern, &b->pattern);
    if (!order) order = stmt_list_compare(a->body, b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct preview_decl_list preview_decl_list_clone(struct preview_decl_list x) {
    struct preview_decl_list copy = COPY(x);
    EACH (item, copy) *item = preview_decl_clone(item);
    return copy;
}
bool preview_decl_list_equal(struct preview_decl_list a, struct preview_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(preview_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int preview_decl_list_compare(struct preview_decl_list a, struct preview_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = preview_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct unsized unsized_clone(const struct unsized *x) {
    struct unsized copy = *x;
    copy.components = ast_component_list_clone(copy.components);
    copy.previews = preview_decl_list_clone(copy.previews);
    return copy;
}
bool unsized_equal(const struct unsized *a, const struct unsized *b) {
    return ast_component_list_equal(a->components, b->components) && preview_decl_list_equal(a->previews, b->previews);
}
int unsized_compare(const struct unsized *a, const struct unsized *b) {
    int order = ast_component_list_compare(a->components, b->components);
    return order ? order : preview_decl_list_compare(a->previews, b->previews);
}
struct binding_pair binding_pair_clone(const struct binding_pair *x) {
    return *x;
}
bool binding_pair_equal(const struct binding_pair *a, const struct binding_pair *b) {
    return a->value == b->value && a->edit == b->edit && syntax_span_equal(a->span, b->span);
}
int binding_pair_compare(const struct binding_pair *a, const struct binding_pair *b) {
    int order = (a->value > b->value) - (a->value < b->value);
    if (!order) order = (a->edit > b->edit) - (a->edit < b->edit);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct slice_slice_pair_expr_map slice_slice_pair_expr_map_clone(struct slice_slice_pair_expr_map x) {
    struct slice_slice_pair_expr_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_clone(&item->value);
    }
    return copy;
}
bool slice_slice_pair_expr_map_equal(struct slice_slice_pair_expr_map a, struct slice_slice_pair_expr_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && expr_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_expr_map_compare(struct slice_slice_pair_expr_map a, struct slice_slice_pair_expr_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_map slice_syntax_span_map_clone(struct slice_syntax_span_map x) {
    struct slice_syntax_span_map copy = COPY(x);
    return copy;
}
bool slice_syntax_span_map_equal(struct slice_syntax_span_map a, struct slice_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_map_compare(struct slice_syntax_span_map a, struct slice_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_field_default_map slice_slice_pair_field_default_map_clone(struct slice_slice_pair_field_default_map x) {
    struct slice_slice_pair_field_default_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_field_default_map_equal(struct slice_slice_pair_field_default_map a, struct slice_slice_pair_field_default_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && field_default_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_field_default_map_compare(struct slice_slice_pair_field_default_map a, struct slice_slice_pair_field_default_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = field_default_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_enum_vocab_map slice_enum_vocab_map_clone(struct slice_enum_vocab_map x) {
    struct slice_enum_vocab_map copy = COPY(x);
    EACH (item, copy) {
        item->value = enum_vocab_clone(&item->value);
    }
    return copy;
}
bool slice_enum_vocab_map_equal(struct slice_enum_vocab_map a, struct slice_enum_vocab_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && enum_vocab_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_enum_vocab_map_compare(struct slice_enum_vocab_map a, struct slice_enum_vocab_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = enum_vocab_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_refinement_list scalar_refinement_list_clone(struct scalar_refinement_list x) {
    struct scalar_refinement_list copy = COPY(x);
    return copy;
}
bool scalar_refinement_list_equal(struct scalar_refinement_list a, struct scalar_refinement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scalar_refinement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scalar_refinement_list_compare(struct scalar_refinement_list a, struct scalar_refinement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scalar_refinement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_fragment_decl_map slice_slice_pair_fragment_decl_map_clone(struct slice_slice_pair_fragment_decl_map x) {
    struct slice_slice_pair_fragment_decl_map copy = COPY(x);
    EACH (item, copy) {
        item->value = fragment_decl_clone(&item->value);
    }
    return copy;
}
bool slice_slice_pair_fragment_decl_map_equal(struct slice_slice_pair_fragment_decl_map a, struct slice_slice_pair_fragment_decl_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && fragment_decl_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_fragment_decl_map_compare(struct slice_slice_pair_fragment_decl_map a, struct slice_slice_pair_fragment_decl_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fragment_decl_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_named_slot_list_map slice_named_slot_list_map_clone(struct slice_named_slot_list_map x) {
    struct slice_named_slot_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = named_slot_list_clone(item->value);
    }
    return copy;
}
bool slice_named_slot_list_map_equal(struct slice_named_slot_list_map a, struct slice_named_slot_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && named_slot_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_named_slot_list_map_compare(struct slice_named_slot_list_map a, struct slice_named_slot_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = named_slot_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_chrome_decl_map slice_chrome_decl_map_clone(struct slice_chrome_decl_map x) {
    struct slice_chrome_decl_map copy = COPY(x);
    EACH (item, copy) {
        item->value = chrome_decl_clone(&item->value);
    }
    return copy;
}
bool slice_chrome_decl_map_equal(struct slice_chrome_decl_map a, struct slice_chrome_decl_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && chrome_decl_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_chrome_decl_map_compare(struct slice_chrome_decl_map a, struct slice_chrome_decl_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = chrome_decl_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct assert_decl_list assert_decl_list_clone(struct assert_decl_list x) {
    struct assert_decl_list copy = COPY(x);
    EACH (item, copy) *item = assert_decl_clone(item);
    return copy;
}
bool assert_decl_list_equal(struct assert_decl_list a, struct assert_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(assert_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int assert_decl_list_compare(struct assert_decl_list a, struct assert_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = assert_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct assert_scenario_decl_list assert_scenario_decl_list_clone(struct assert_scenario_decl_list x) {
    struct assert_scenario_decl_list copy = COPY(x);
    EACH (item, copy) *item = assert_scenario_decl_clone(item);
    return copy;
}
bool assert_scenario_decl_list_equal(struct assert_scenario_decl_list a, struct assert_scenario_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(assert_scenario_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int assert_scenario_decl_list_compare(struct assert_scenario_decl_list a, struct assert_scenario_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = assert_scenario_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct app_capability_list app_capability_list_clone(struct app_capability_list x) {
    struct app_capability_list copy = COPY(x);
    return copy;
}
bool app_capability_list_equal(struct app_capability_list a, struct app_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(app_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int app_capability_list_compare(struct app_capability_list a, struct app_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = app_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct app_decl app_decl_clone(const struct app_decl *x) {
    struct app_decl copy = *x;
    copy.capabilities = app_capability_list_clone(copy.capabilities);
    return copy;
}
bool app_decl_equal(const struct app_decl *a, const struct app_decl *b) {
    return slice_equal(a->root, b->root) && app_capability_list_equal(a->capabilities, b->capabilities) && syntax_span_equal(a->span, b->span);
}
int app_decl_compare(const struct app_decl *a, const struct app_decl *b) {
    int order = slice_compare(a->root, b->root);
    if (!order) order = app_capability_list_compare(a->capabilities, b->capabilities);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct app_decl_option app_decl_option_clone(struct app_decl_option x) {
    struct app_decl_option copy = x;
    if (copy.some) copy.value = app_decl_clone(&copy.value);
    return copy;
}
bool app_decl_option_equal(struct app_decl_option a, struct app_decl_option b) {
    return a.some == b.some && (!a.some || app_decl_equal(&a.value, &b.value));
}
int app_decl_option_compare(struct app_decl_option a, struct app_decl_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return app_decl_compare(&a.value, &b.value);
}
struct slice_type_expr_map slice_type_expr_map_clone(struct slice_type_expr_map x) {
    struct slice_type_expr_map copy = COPY(x);
    EACH (item, copy) {
        item->value = type_expr_clone(&item->value);
    }
    return copy;
}
bool slice_type_expr_map_equal(struct slice_type_expr_map a, struct slice_type_expr_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && type_expr_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_type_expr_map_compare(struct slice_type_expr_map a, struct slice_type_expr_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = type_expr_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct data_decl_list data_decl_list_clone(struct data_decl_list x) {
    struct data_decl_list copy = COPY(x);
    EACH (item, copy) *item = data_decl_clone(item);
    return copy;
}
bool data_decl_list_equal(struct data_decl_list a, struct data_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_decl_list_compare(struct data_decl_list a, struct data_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct external_paths external_paths_clone(const struct external_paths *x) {
    struct external_paths copy = *x;
    copy.prefixes = slice_list_clone(copy.prefixes);
    copy.exact = slice_list_clone(copy.exact);
    return copy;
}
bool external_paths_equal(const struct external_paths *a, const struct external_paths *b) {
    return slice_list_equal(a->prefixes, b->prefixes) && slice_list_equal(a->exact, b->exact);
}
int external_paths_compare(const struct external_paths *a, const struct external_paths *b) {
    int order = slice_list_compare(a->prefixes, b->prefixes);
    return order ? order : slice_list_compare(a->exact, b->exact);
}
struct v_next_syntax v_next_syntax_clone(const struct v_next_syntax *x) {
    struct v_next_syntax copy = *x;
    copy.prop_defaults = slice_slice_pair_expr_map_clone(copy.prop_defaults);
    copy.sized = slice_syntax_span_map_clone(copy.sized);
    copy.unsized_app = copy.unsized_app ? BOX(unsized_clone(copy.unsized_app)) : nullptr;
    copy.field_defaults = slice_slice_pair_field_default_map_clone(copy.field_defaults);
    copy.byte_bounds = slice_slice_pair_u32_map_clone(copy.byte_bounds);
    copy.enum_vocabs = slice_enum_vocab_map_clone(copy.enum_vocabs);
    copy.refinements = scalar_refinement_list_clone(copy.refinements);
    copy.fragments = slice_slice_pair_fragment_decl_map_clone(copy.fragments);
    copy.named_slots = slice_named_slot_list_map_clone(copy.named_slots);
    copy.chrome = slice_chrome_decl_map_clone(copy.chrome);
    copy.asserts = assert_decl_list_clone(copy.asserts);
    copy.assert_scenarios = assert_scenario_decl_list_clone(copy.assert_scenarios);
    copy.previews = preview_decl_list_clone(copy.previews);
    copy.app = app_decl_option_clone(copy.app);
    copy.holes = syntax_span_list_clone(copy.holes);
    copy.api_settings = slice_syntax_span_pair_list_clone(copy.api_settings);
    copy.api_aliases = slice_slice_pair_slice_map_clone(copy.api_aliases);
    copy.source_shapes = slice_type_expr_map_clone(copy.source_shapes);
    copy.data_decls = data_decl_list_clone(copy.data_decls);
    copy.route_static_pages = slice_slice_list_map_clone(copy.route_static_pages);
    copy.external_paths = external_paths_clone(&copy.external_paths);
    return copy;
}
bool v_next_syntax_equal(const struct v_next_syntax *a, const struct v_next_syntax *b) {
    return a->element_media == b->element_media && slice_option_equal(a->media_viewport, b->media_viewport) && slice_slice_pair_expr_map_equal(a->prop_defaults, b->prop_defaults) && slice_syntax_span_map_equal(a->sized, b->sized) && (a->unsized_app == b->unsized_app || (a->unsized_app && b->unsized_app && unsized_equal(a->unsized_app, b->unsized_app))) && slice_slice_pair_field_default_map_equal(a->field_defaults, b->field_defaults) && slice_slice_pair_u32_map_equal(a->byte_bounds, b->byte_bounds) && slice_enum_vocab_map_equal(a->enum_vocabs, b->enum_vocabs) && scalar_refinement_list_equal(a->refinements, b->refinements) && slice_slice_pair_fragment_decl_map_equal(a->fragments, b->fragments) && slice_named_slot_list_map_equal(a->named_slots, b->named_slots) && slice_chrome_decl_map_equal(a->chrome, b->chrome) && assert_decl_list_equal(a->asserts, b->asserts) && assert_scenario_decl_list_equal(a->assert_scenarios, b->assert_scenarios) && preview_decl_list_equal(a->previews, b->previews) && size_range_equal(a->preview_fallbacks, b->preview_fallbacks) && app_decl_option_equal(a->app, b->app) && syntax_span_list_equal(a->holes, b->holes) && slice_syntax_span_pair_list_equal(a->api_settings, b->api_settings) && slice_slice_pair_slice_map_equal(a->api_aliases, b->api_aliases) && slice_type_expr_map_equal(a->source_shapes, b->source_shapes) && data_decl_list_equal(a->data_decls, b->data_decls) && slice_slice_list_map_equal(a->route_static_pages, b->route_static_pages) && external_paths_equal(&a->external_paths, &b->external_paths) && a->share_all_calls == b->share_all_calls && a->keep_keyed_calls == b->keep_keyed_calls;
}
int v_next_syntax_compare(const struct v_next_syntax *a, const struct v_next_syntax *b) {
    int order = (a->element_media > b->element_media) - (a->element_media < b->element_media);
    if (!order) order = slice_option_compare(a->media_viewport, b->media_viewport);
    if (!order) order = slice_slice_pair_expr_map_compare(a->prop_defaults, b->prop_defaults);
    if (!order) order = slice_syntax_span_map_compare(a->sized, b->sized);
    if (!order) order = (!a->unsized_app || !b->unsized_app ? !!a->unsized_app - !!b->unsized_app : unsized_compare(a->unsized_app, b->unsized_app));
    if (!order) order = slice_slice_pair_field_default_map_compare(a->field_defaults, b->field_defaults);
    if (!order) order = slice_slice_pair_u32_map_compare(a->byte_bounds, b->byte_bounds);
    if (!order) order = slice_enum_vocab_map_compare(a->enum_vocabs, b->enum_vocabs);
    if (!order) order = scalar_refinement_list_compare(a->refinements, b->refinements);
    if (!order) order = slice_slice_pair_fragment_decl_map_compare(a->fragments, b->fragments);
    if (!order) order = slice_named_slot_list_map_compare(a->named_slots, b->named_slots);
    if (!order) order = slice_chrome_decl_map_compare(a->chrome, b->chrome);
    if (!order) order = assert_decl_list_compare(a->asserts, b->asserts);
    if (!order) order = assert_scenario_decl_list_compare(a->assert_scenarios, b->assert_scenarios);
    if (!order) order = preview_decl_list_compare(a->previews, b->previews);
    if (!order) order = size_range_compare(a->preview_fallbacks, b->preview_fallbacks);
    if (!order) order = app_decl_option_compare(a->app, b->app);
    if (!order) order = syntax_span_list_compare(a->holes, b->holes);
    if (!order) order = slice_syntax_span_pair_list_compare(a->api_settings, b->api_settings);
    if (!order) order = slice_slice_pair_slice_map_compare(a->api_aliases, b->api_aliases);
    if (!order) order = slice_type_expr_map_compare(a->source_shapes, b->source_shapes);
    if (!order) order = data_decl_list_compare(a->data_decls, b->data_decls);
    if (!order) order = slice_slice_list_map_compare(a->route_static_pages, b->route_static_pages);
    if (!order) order = external_paths_compare(&a->external_paths, &b->external_paths);
    if (!order) order = (a->share_all_calls > b->share_all_calls) - (a->share_all_calls < b->share_all_calls);
    return order ? order : (a->keep_keyed_calls > b->keep_keyed_calls) - (a->keep_keyed_calls < b->keep_keyed_calls);
}
struct named_slot named_slot_clone(const struct named_slot *x) {
    return *x;
}
bool named_slot_equal(const struct named_slot *a, const struct named_slot *b) {
    return slice_equal(a->name, b->name) && a->required == b->required;
}
int named_slot_compare(const struct named_slot *a, const struct named_slot *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : (a->required > b->required) - (a->required < b->required);
}
struct loaded_data_file loaded_data_file_clone(const struct loaded_data_file *x) {
    return *x;
}
bool loaded_data_file_equal(const struct loaded_data_file *a, const struct loaded_data_file *b) {
    return a->format == b->format && slice_equal(a->display_path, b->display_path) && slice_equal(a->text, b->text);
}
int loaded_data_file_compare(const struct loaded_data_file *a, const struct loaded_data_file *b) {
    int order = (a->format > b->format) - (a->format < b->format);
    if (!order) order = slice_compare(a->display_path, b->display_path);
    return order ? order : slice_compare(a->text, b->text);
}
struct loaded_data_file_option loaded_data_file_option_clone(struct loaded_data_file_option x) {
    return x;
}
bool loaded_data_file_option_equal(struct loaded_data_file_option a, struct loaded_data_file_option b) {
    return a.some == b.some && (!a.some || loaded_data_file_equal(&a.value, &b.value));
}
int loaded_data_file_option_compare(struct loaded_data_file_option a, struct loaded_data_file_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return loaded_data_file_compare(&a.value, &b.value);
}
struct data_decl data_decl_clone(const struct data_decl *x) {
    struct data_decl copy = *x;
    copy.ty = type_expr_clone(&copy.ty);
    copy.inline_expr = expr_option_clone(copy.inline_expr);
    return copy;
}
bool data_decl_equal(const struct data_decl *a, const struct data_decl *b) {
    return slice_equal(a->name, b->name) && type_expr_equal(&a->ty, &b->ty) && slice_equal(a->path, b->path) && expr_option_equal(a->inline_expr, b->inline_expr) && syntax_span_equal(a->span, b->span) && syntax_span_equal(a->path_span, b->path_span) && loaded_data_file_option_equal(a->loaded, b->loaded);
}
int data_decl_compare(const struct data_decl *a, const struct data_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = type_expr_compare(&a->ty, &b->ty);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = expr_option_compare(a->inline_expr, b->inline_expr);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = syntax_span_compare(a->path_span, b->path_span);
    return order ? order : loaded_data_file_option_compare(a->loaded, b->loaded);
}
struct enum_vocab enum_vocab_clone(const struct enum_vocab *x) {
    struct enum_vocab copy = *x;
    copy.values = slice_list_clone(copy.values);
    return copy;
}
bool enum_vocab_equal(const struct enum_vocab *a, const struct enum_vocab *b) {
    return slice_list_equal(a->values, b->values) && slice_option_equal(a->default_, b->default_) && syntax_span_equal(a->span, b->span);
}
int enum_vocab_compare(const struct enum_vocab *a, const struct enum_vocab *b) {
    int order = slice_list_compare(a->values, b->values);
    if (!order) order = slice_option_compare(a->default_, b->default_);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct refinement_target refinement_target_clone(const struct refinement_target *x) {
    return *x;
}
bool refinement_target_equal(const struct refinement_target *a, const struct refinement_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REFINEMENT_TARGET_SHAPE_FIELD:
        return slice_equal(a->shape_field.shape, b->shape_field.shape) && slice_equal(a->shape_field.field, b->shape_field.field);
    case REFINEMENT_TARGET_PROP:
        return slice_equal(a->prop.component, b->prop.component) && slice_equal(a->prop.prop, b->prop.prop);
    case REFINEMENT_TARGET_STATE:
        return slice_equal(a->state.component, b->state.component) && slice_equal(a->state.state, b->state.state);
    case REFINEMENT_TARGET_FN_PARAM:
        return slice_equal(a->fn_param.func, b->fn_param.func) && slice_equal(a->fn_param.param, b->fn_param.param);
    case REFINEMENT_TARGET_FN_RET:
        return slice_equal(a->fn_ret.func, b->fn_ret.func);
    case REFINEMENT_TARGET_ACTION_PARAM:
        return slice_equal(a->action_param.component, b->action_param.component) && slice_equal(a->action_param.action, b->action_param.action) && slice_equal(a->action_param.param, b->action_param.param);
    case REFINEMENT_TARGET_DATA:
        return slice_equal(a->data.name, b->data.name);
    default:
        return true;
    }
}
int refinement_target_compare(const struct refinement_target *a, const struct refinement_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REFINEMENT_TARGET_SHAPE_FIELD: {
        int order = slice_compare(a->shape_field.shape, b->shape_field.shape);
        return order ? order : slice_compare(a->shape_field.field, b->shape_field.field);
    }
    case REFINEMENT_TARGET_PROP: {
        int order = slice_compare(a->prop.component, b->prop.component);
        return order ? order : slice_compare(a->prop.prop, b->prop.prop);
    }
    case REFINEMENT_TARGET_STATE: {
        int order = slice_compare(a->state.component, b->state.component);
        return order ? order : slice_compare(a->state.state, b->state.state);
    }
    case REFINEMENT_TARGET_FN_PARAM: {
        int order = slice_compare(a->fn_param.func, b->fn_param.func);
        return order ? order : slice_compare(a->fn_param.param, b->fn_param.param);
    }
    case REFINEMENT_TARGET_FN_RET: {
        return slice_compare(a->fn_ret.func, b->fn_ret.func);
    }
    case REFINEMENT_TARGET_ACTION_PARAM: {
        int order = slice_compare(a->action_param.component, b->action_param.component);
        if (!order) order = slice_compare(a->action_param.action, b->action_param.action);
        return order ? order : slice_compare(a->action_param.param, b->action_param.param);
    }
    case REFINEMENT_TARGET_DATA: {
        return slice_compare(a->data.name, b->data.name);
    }
    default:
        return 0;
    }
}
struct refinement_kind refinement_kind_clone(const struct refinement_kind *x) {
    return *x;
}
bool refinement_kind_equal(const struct refinement_kind *a, const struct refinement_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REFINEMENT_KIND_RANGE:
        return a->range.min == b->range.min && a->range.max == b->range.max;
    default:
        return true;
    }
}
int refinement_kind_compare(const struct refinement_kind *a, const struct refinement_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REFINEMENT_KIND_RANGE: {
        int order = (a->range.min > b->range.min) - (a->range.min < b->range.min);
        return order ? order : (a->range.max > b->range.max) - (a->range.max < b->range.max);
    }
    default:
        return 0;
    }
}
struct scalar_refinement scalar_refinement_clone(const struct scalar_refinement *x) {
    return *x;
}
bool scalar_refinement_equal(const struct scalar_refinement *a, const struct scalar_refinement *b) {
    return refinement_target_equal(&a->target, &b->target) && refinement_kind_equal(&a->kind, &b->kind) && syntax_span_equal(a->span, b->span);
}
int scalar_refinement_compare(const struct scalar_refinement *a, const struct scalar_refinement *b) {
    int order = refinement_target_compare(&a->target, &b->target);
    if (!order) order = refinement_kind_compare(&a->kind, &b->kind);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct fragment_decl fragment_decl_clone(const struct fragment_decl *x) {
    struct fragment_decl copy = *x;
    copy.params = syntax_ast_param_list_clone(copy.params);
    copy.body = ast_node_list_clone(copy.body);
    return copy;
}
bool fragment_decl_equal(const struct fragment_decl *a, const struct fragment_decl *b) {
    return slice_equal(a->name, b->name) && syntax_ast_param_list_equal(a->params, b->params) && ast_node_list_equal(a->body, b->body) && syntax_span_equal(a->span, b->span);
}
int fragment_decl_compare(const struct fragment_decl *a, const struct fragment_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_ast_param_list_compare(a->params, b->params);
    if (!order) order = ast_node_list_compare(a->body, b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct chrome_decl chrome_decl_clone(const struct chrome_decl *x) {
    struct chrome_decl copy = *x;
    copy.title = expr_option_clone(copy.title);
    copy.tab_bar = expr_option_clone(copy.tab_bar);
    copy.bar = expr_option_clone(copy.bar);
    return copy;
}
bool chrome_decl_equal(const struct chrome_decl *a, const struct chrome_decl *b) {
    return expr_option_equal(a->title, b->title) && expr_option_equal(a->tab_bar, b->tab_bar) && expr_option_equal(a->bar, b->bar) && a->scroll_edge_primary == b->scroll_edge_primary && syntax_span_equal(a->span, b->span);
}
int chrome_decl_compare(const struct chrome_decl *a, const struct chrome_decl *b) {
    int order = expr_option_compare(a->title, b->title);
    if (!order) order = expr_option_compare(a->tab_bar, b->tab_bar);
    if (!order) order = expr_option_compare(a->bar, b->bar);
    if (!order) order = (a->scroll_edge_primary > b->scroll_edge_primary) - (a->scroll_edge_primary < b->scroll_edge_primary);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct assert_decl assert_decl_clone(const struct assert_decl *x) {
    struct assert_decl copy = *x;
    copy.lhs = expr_clone(&copy.lhs);
    copy.rhs = expr_option_clone(copy.rhs);
    return copy;
}
bool assert_decl_equal(const struct assert_decl *a, const struct assert_decl *b) {
    return expr_equal(&a->lhs, &b->lhs) && expr_option_equal(a->rhs, b->rhs) && syntax_span_equal(a->span, b->span);
}
int assert_decl_compare(const struct assert_decl *a, const struct assert_decl *b) {
    int order = expr_compare(&a->lhs, &b->lhs);
    if (!order) order = expr_option_compare(a->rhs, b->rhs);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct assert_step assert_step_clone(const struct assert_step *x) {
    struct assert_step copy = *x;
    switch (copy.kind) {
    case ASSERT_STEP_DO:
        copy.do_.args = expr_list_clone(copy.do_.args);
        break;
    case ASSERT_STEP_EXPECT:
        copy.expect.lhs = expr_clone(&copy.expect.lhs);
        copy.expect.rhs = expr_option_clone(copy.expect.rhs);
        break;
    default:
        break;
    }
    return copy;
}
bool assert_step_equal(const struct assert_step *a, const struct assert_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ASSERT_STEP_DO:
        return slice_equal(a->do_.action, b->do_.action) && expr_list_equal(a->do_.args, b->do_.args) && syntax_span_equal(a->do_.span, b->do_.span);
    case ASSERT_STEP_EXPECT:
        return expr_equal(&a->expect.lhs, &b->expect.lhs) && expr_option_equal(a->expect.rhs, b->expect.rhs) && syntax_span_equal(a->expect.span, b->expect.span);
    default:
        return true;
    }
}
int assert_step_compare(const struct assert_step *a, const struct assert_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ASSERT_STEP_DO: {
        int order = slice_compare(a->do_.action, b->do_.action);
        if (!order) order = expr_list_compare(a->do_.args, b->do_.args);
        return order ? order : syntax_span_compare(a->do_.span, b->do_.span);
    }
    case ASSERT_STEP_EXPECT: {
        int order = expr_compare(&a->expect.lhs, &b->expect.lhs);
        if (!order) order = expr_option_compare(a->expect.rhs, b->expect.rhs);
        return order ? order : syntax_span_compare(a->expect.span, b->expect.span);
    }
    default:
        return 0;
    }
}
struct assert_step_list assert_step_list_clone(struct assert_step_list x) {
    struct assert_step_list copy = COPY(x);
    EACH (item, copy) *item = assert_step_clone(item);
    return copy;
}
bool assert_step_list_equal(struct assert_step_list a, struct assert_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(assert_step_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int assert_step_list_compare(struct assert_step_list a, struct assert_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = assert_step_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct assert_scenario_decl assert_scenario_decl_clone(const struct assert_scenario_decl *x) {
    struct assert_scenario_decl copy = *x;
    copy.args = ast_attr_list_clone(copy.args);
    copy.steps = assert_step_list_clone(copy.steps);
    return copy;
}
bool assert_scenario_decl_equal(const struct assert_scenario_decl *a, const struct assert_scenario_decl *b) {
    return slice_equal(a->component, b->component) && ast_attr_list_equal(a->args, b->args) && assert_step_list_equal(a->steps, b->steps) && syntax_span_equal(a->span, b->span);
}
int assert_scenario_decl_compare(const struct assert_scenario_decl *a, const struct assert_scenario_decl *b) {
    int order = slice_compare(a->component, b->component);
    if (!order) order = ast_attr_list_compare(a->args, b->args);
    if (!order) order = assert_step_list_compare(a->steps, b->steps);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct preview_decl preview_decl_clone(const struct preview_decl *x) {
    struct preview_decl copy = *x;
    copy.options = ast_attr_list_clone(copy.options);
    copy.provides = ast_binding_list_clone(copy.provides);
    copy.body = ast_node_list_clone(copy.body);
    return copy;
}
bool preview_decl_equal(const struct preview_decl *a, const struct preview_decl *b) {
    return slice_equal(a->name, b->name) && ast_attr_list_equal(a->options, b->options) && ast_binding_list_equal(a->provides, b->provides) && ast_node_list_equal(a->body, b->body) && syntax_span_equal(a->span, b->span);
}
int preview_decl_compare(const struct preview_decl *a, const struct preview_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = ast_attr_list_compare(a->options, b->options);
    if (!order) order = ast_binding_list_compare(a->provides, b->provides);
    if (!order) order = ast_node_list_compare(a->body, b->body);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct app_capability app_capability_clone(const struct app_capability *x) {
    return *x;
}
bool app_capability_equal(const struct app_capability *a, const struct app_capability *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case APP_CAPABILITY_HTTP:
        return slice_equal(a->http.status, b->http.status) && syntax_span_equal(a->http.span, b->http.span);
    case APP_CAPABILITY_ROUTES:
        return syntax_span_equal(a->routes, b->routes);
    case APP_CAPABILITY_TIMERS:
        return syntax_span_equal(a->timers, b->timers);
    case APP_CAPABILITY_STORAGE:
        return syntax_span_equal(a->storage, b->storage);
    case APP_CAPABILITY_NAMED:
        return slice_equal(a->named.name, b->named.name) && syntax_span_equal(a->named.span, b->named.span);
    default:
        return true;
    }
}
int app_capability_compare(const struct app_capability *a, const struct app_capability *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case APP_CAPABILITY_HTTP: {
        int order = slice_compare(a->http.status, b->http.status);
        return order ? order : syntax_span_compare(a->http.span, b->http.span);
    }
    case APP_CAPABILITY_ROUTES: {
        return syntax_span_compare(a->routes, b->routes);
    }
    case APP_CAPABILITY_TIMERS: {
        return syntax_span_compare(a->timers, b->timers);
    }
    case APP_CAPABILITY_STORAGE: {
        return syntax_span_compare(a->storage, b->storage);
    }
    case APP_CAPABILITY_NAMED: {
        int order = slice_compare(a->named.name, b->named.name);
        return order ? order : syntax_span_compare(a->named.span, b->named.span);
    }
    default:
        return 0;
    }
}
struct route_param_kind_ast route_param_kind_ast_clone(const struct route_param_kind_ast *x) {
    return *x;
}
bool route_param_kind_ast_equal(const struct route_param_kind_ast *a, const struct route_param_kind_ast *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROUTE_PARAM_KIND_AST_ENUM:
        return slice_equal(a->enum_, b->enum_);
    default:
        return true;
    }
}
int route_param_kind_ast_compare(const struct route_param_kind_ast *a, const struct route_param_kind_ast *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROUTE_PARAM_KIND_AST_ENUM: {
        return slice_compare(a->enum_, b->enum_);
    }
    default:
        return 0;
    }
}
struct route_path_param_decl route_path_param_decl_clone(const struct route_path_param_decl *x) {
    return *x;
}
bool route_path_param_decl_equal(const struct route_path_param_decl *a, const struct route_path_param_decl *b) {
    return slice_equal(a->name, b->name) && route_param_kind_ast_equal(&a->kind, &b->kind) && syntax_span_equal(a->span, b->span);
}
int route_path_param_decl_compare(const struct route_path_param_decl *a, const struct route_path_param_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = route_param_kind_ast_compare(&a->kind, &b->kind);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct route_query_param_decl route_query_param_decl_clone(const struct route_query_param_decl *x) {
    return *x;
}
bool route_query_param_decl_equal(const struct route_query_param_decl *a, const struct route_query_param_decl *b) {
    return slice_equal(a->name, b->name) && route_param_kind_ast_equal(&a->kind, &b->kind) && slice_option_equal(a->default_value, b->default_value) && a->identity == b->identity && syntax_span_equal(a->span, b->span);
}
int route_query_param_decl_compare(const struct route_query_param_decl *a, const struct route_query_param_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = route_param_kind_ast_compare(&a->kind, &b->kind);
    if (!order) order = slice_option_compare(a->default_value, b->default_value);
    if (!order) order = (a->identity > b->identity) - (a->identity < b->identity);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct route_path_param_decl_list route_path_param_decl_list_clone(struct route_path_param_decl_list x) {
    struct route_path_param_decl_list copy = COPY(x);
    return copy;
}
bool route_path_param_decl_list_equal(struct route_path_param_decl_list a, struct route_path_param_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_path_param_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_path_param_decl_list_compare(struct route_path_param_decl_list a, struct route_path_param_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_path_param_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_redirect_decl route_redirect_decl_clone(const struct route_redirect_decl *x) {
    struct route_redirect_decl copy = *x;
    copy.typed_params = route_path_param_decl_list_clone(copy.typed_params);
    return copy;
}
bool route_redirect_decl_equal(const struct route_redirect_decl *a, const struct route_redirect_decl *b) {
    return slice_equal(a->from_pattern, b->from_pattern) && route_path_param_decl_list_equal(a->typed_params, b->typed_params) && slice_equal(a->to_route, b->to_route) && a->status == b->status && syntax_span_equal(a->span, b->span);
}
int route_redirect_decl_compare(const struct route_redirect_decl *a, const struct route_redirect_decl *b) {
    int order = slice_compare(a->from_pattern, b->from_pattern);
    if (!order) order = route_path_param_decl_list_compare(a->typed_params, b->typed_params);
    if (!order) order = slice_compare(a->to_route, b->to_route);
    if (!order) order = (a->status > b->status) - (a->status < b->status);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct route_guard_decl route_guard_decl_clone(const struct route_guard_decl *x) {
    struct route_guard_decl copy = *x;
    copy.condition = expr_clone(&copy.condition);
    return copy;
}
bool route_guard_decl_equal(const struct route_guard_decl *a, const struct route_guard_decl *b) {
    return expr_equal(&a->condition, &b->condition) && slice_equal(a->redirect_to, b->redirect_to) && syntax_span_equal(a->span, b->span);
}
int route_guard_decl_compare(const struct route_guard_decl *a, const struct route_guard_decl *b) {
    int order = expr_compare(&a->condition, &b->condition);
    if (!order) order = slice_compare(a->redirect_to, b->redirect_to);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct route_query_param_decl_list route_query_param_decl_list_clone(struct route_query_param_decl_list x) {
    struct route_query_param_decl_list copy = COPY(x);
    return copy;
}
bool route_query_param_decl_list_equal(struct route_query_param_decl_list a, struct route_query_param_decl_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_query_param_decl_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_query_param_decl_list_compare(struct route_query_param_decl_list a, struct route_query_param_decl_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_query_param_decl_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_guard_decl_option route_guard_decl_option_clone(struct route_guard_decl_option x) {
    struct route_guard_decl_option copy = x;
    if (copy.some) copy.value = route_guard_decl_clone(&copy.value);
    return copy;
}
bool route_guard_decl_option_equal(struct route_guard_decl_option a, struct route_guard_decl_option b) {
    return a.some == b.some && (!a.some || route_guard_decl_equal(&a.value, &b.value));
}
int route_guard_decl_option_compare(struct route_guard_decl_option a, struct route_guard_decl_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_guard_decl_compare(&a.value, &b.value);
}
struct route_decl route_decl_clone(const struct route_decl *x) {
    struct route_decl copy = *x;
    copy.path_params = route_path_param_decl_list_clone(copy.path_params);
    copy.query_params = route_query_param_decl_list_clone(copy.query_params);
    copy.guard = route_guard_decl_option_clone(copy.guard);
    copy.fields = ast_attr_list_clone(copy.fields);
    return copy;
}
bool route_decl_equal(const struct route_decl *a, const struct route_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->pattern, b->pattern) && size_option_equal(a->parent, b->parent) && syntax_span_option_equal(a->mount, b->mount) && a->tab == b->tab && a->notfound == b->notfound && a->split == b->split && slice_option_equal(a->presentation, b->presentation) && a->presentation_written == b->presentation_written && slice_option_equal(a->component, b->component) && route_path_param_decl_list_equal(a->path_params, b->path_params) && route_query_param_decl_list_equal(a->query_params, b->query_params) && route_guard_decl_option_equal(a->guard, b->guard) && ast_attr_list_equal(a->fields, b->fields) && syntax_span_equal(a->span, b->span);
}
int route_decl_compare(const struct route_decl *a, const struct route_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    if (!order) order = size_option_compare(a->parent, b->parent);
    if (!order) order = syntax_span_option_compare(a->mount, b->mount);
    if (!order) order = (a->tab > b->tab) - (a->tab < b->tab);
    if (!order) order = (a->notfound > b->notfound) - (a->notfound < b->notfound);
    if (!order) order = (a->split > b->split) - (a->split < b->split);
    if (!order) order = slice_option_compare(a->presentation, b->presentation);
    if (!order) order = (a->presentation_written > b->presentation_written) - (a->presentation_written < b->presentation_written);
    if (!order) order = slice_option_compare(a->component, b->component);
    if (!order) order = route_path_param_decl_list_compare(a->path_params, b->path_params);
    if (!order) order = route_query_param_decl_list_compare(a->query_params, b->query_params);
    if (!order) order = route_guard_decl_option_compare(a->guard, b->guard);
    if (!order) order = ast_attr_list_compare(a->fields, b->fields);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct route_param route_param_clone(const struct route_param *x) {
    return *x;
}
bool route_param_equal(const struct route_param *a, const struct route_param *b) {
    return (a->kind == b->kind || (a->kind && b->kind && route_param_kind_ast_equal(a->kind, b->kind))) && slice_option_equal(a->default_value, b->default_value) && a->is_query == b->is_query && syntax_span_equal(a->span, b->span);
}
int route_param_compare(const struct route_param *a, const struct route_param *b) {
    int order = (!a->kind || !b->kind ? !!a->kind - !!b->kind : route_param_kind_ast_compare(a->kind, b->kind));
    if (!order) order = slice_option_compare(a->default_value, b->default_value);
    if (!order) order = (a->is_query > b->is_query) - (a->is_query < b->is_query);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct class_error class_error_clone(const struct class_error *x) {
    return *x;
}
bool class_error_equal(const struct class_error *a, const struct class_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CLASS_ERROR_INVALID:
        return syntax_span_equal(a->invalid, b->invalid);
    case CLASS_ERROR_TOO_MANY_LEAVES:
        return a->too_many_leaves.count == b->too_many_leaves.count && syntax_span_equal(a->too_many_leaves.span, b->too_many_leaves.span);
    default:
        return true;
    }
}
int class_error_compare(const struct class_error *a, const struct class_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CLASS_ERROR_INVALID: {
        return syntax_span_compare(a->invalid, b->invalid);
    }
    case CLASS_ERROR_TOO_MANY_LEAVES: {
        int order = (a->too_many_leaves.count > b->too_many_leaves.count) - (a->too_many_leaves.count < b->too_many_leaves.count);
        return order ? order : syntax_span_compare(a->too_many_leaves.span, b->too_many_leaves.span);
    }
    default:
        return 0;
    }
}
struct const_scalar const_scalar_clone(const struct const_scalar *x) {
    struct const_scalar copy = *x;
    switch (copy.kind) {
    case CONST_SCALAR_SOME:
        copy.some = copy.some ? BOX(const_scalar_clone(copy.some)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool const_scalar_equal(const struct const_scalar *a, const struct const_scalar *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CONST_SCALAR_BOOL:
        return a->bool_ == b->bool_;
    case CONST_SCALAR_NUMBER:
        return a->number == b->number;
    case CONST_SCALAR_STR:
        return slice_equal(a->str, b->str);
    case CONST_SCALAR_SOME:
        return (a->some == b->some || (a->some && b->some && const_scalar_equal(a->some, b->some)));
    default:
        return true;
    }
}
int const_scalar_compare(const struct const_scalar *a, const struct const_scalar *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CONST_SCALAR_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case CONST_SCALAR_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case CONST_SCALAR_STR: {
        return slice_compare(a->str, b->str);
    }
    case CONST_SCALAR_SOME: {
        return (!a->some || !b->some ? !!a->some - !!b->some : const_scalar_compare(a->some, b->some));
    }
    default:
        return 0;
    }
}
struct color_profile_decl color_profile_decl_clone(const struct color_profile_decl *x) {
    struct color_profile_decl copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    return copy;
}
bool color_profile_decl_equal(const struct color_profile_decl *a, const struct color_profile_decl *b) {
    return slice_equal(a->name, b->name) && ast_attr_list_equal(a->attrs, b->attrs) && syntax_span_equal(a->span, b->span);
}
int color_profile_decl_compare(const struct color_profile_decl *a, const struct color_profile_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = ast_attr_list_compare(a->attrs, b->attrs);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct binding_dependencies binding_dependencies_clone(const struct binding_dependencies *x) {
    struct binding_dependencies copy = *x;
    copy.reads = size_list_list_clone(copy.reads);
    copy.order = size_list_clone(copy.order);
    return copy;
}
bool binding_dependencies_equal(const struct binding_dependencies *a, const struct binding_dependencies *b) {
    return size_list_list_equal(a->reads, b->reads) && size_list_equal(a->order, b->order);
}
int binding_dependencies_compare(const struct binding_dependencies *a, const struct binding_dependencies *b) {
    int order = size_list_list_compare(a->reads, b->reads);
    return order ? order : size_list_compare(a->order, b->order);
}
struct thunk_list thunk_list_clone(struct thunk_list x) {
    struct thunk_list copy = COPY(x);
    EACH (item, copy) *item = thunk_clone(item);
    return copy;
}
bool thunk_list_equal(struct thunk_list a, struct thunk_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(thunk_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int thunk_list_compare(struct thunk_list a, struct thunk_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = thunk_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inline_owner_list inline_owner_list_clone(struct inline_owner_list x) {
    struct inline_owner_list copy = COPY(x);
    return copy;
}
bool inline_owner_list_equal(struct inline_owner_list a, struct inline_owner_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(inline_owner_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int inline_owner_list_compare(struct inline_owner_list a, struct inline_owner_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = inline_owner_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct instance_list instance_list_clone(struct instance_list x) {
    struct instance_list copy = COPY(x);
    return copy;
}
bool instance_list_equal(struct instance_list a, struct instance_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(instance_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int instance_list_compare(struct instance_list a, struct instance_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = instance_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_instance_list_map slice_instance_list_map_clone(struct slice_instance_list_map x) {
    struct slice_instance_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = instance_list_clone(item->value);
    }
    return copy;
}
bool slice_instance_list_map_equal(struct slice_instance_list_map a, struct slice_instance_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && instance_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_instance_list_map_compare(struct slice_instance_list_map a, struct slice_instance_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = instance_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_inline_owner_pair_map slice_expr_inline_owner_pair_map_clone(struct slice_expr_inline_owner_pair_map x) {
    struct slice_expr_inline_owner_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_inline_owner_pair_clone(&item->value);
    }
    return copy;
}
bool slice_expr_inline_owner_pair_map_equal(struct slice_expr_inline_owner_pair_map a, struct slice_expr_inline_owner_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_inline_owner_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_expr_inline_owner_pair_map_compare(struct slice_expr_inline_owner_pair_map a, struct slice_expr_inline_owner_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_inline_owner_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_map slice_expr_map_clone(struct slice_expr_map x) {
    struct slice_expr_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_clone(&item->value);
    }
    return copy;
}
bool slice_expr_map_equal(struct slice_expr_map a, struct slice_expr_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_expr_map_compare(struct slice_expr_map a, struct slice_expr_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct owned_row_list owned_row_list_clone(struct owned_row_list x) {
    struct owned_row_list copy = COPY(x);
    EACH (item, copy) *item = owned_row_clone(item);
    return copy;
}
bool owned_row_list_equal(struct owned_row_list a, struct owned_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(owned_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int owned_row_list_compare(struct owned_row_list a, struct owned_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = owned_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_inline_owner_u32_pair_map slice_inline_owner_u32_pair_map_clone(struct slice_inline_owner_u32_pair_map x) {
    struct slice_inline_owner_u32_pair_map copy = COPY(x);
    return copy;
}
bool slice_inline_owner_u32_pair_map_equal(struct slice_inline_owner_u32_pair_map a, struct slice_inline_owner_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && inline_owner_u32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_inline_owner_u32_pair_map_compare(struct slice_inline_owner_u32_pair_map a, struct slice_inline_owner_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = inline_owner_u32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expanded expanded_clone(const struct expanded *x) {
    struct expanded copy = *x;
    copy.root = ast_component_clone(&copy.root);
    copy.framed_tasks = task_list_clone(copy.framed_tasks);
    copy.task_frames = slice_syntax_span_map_clone(copy.task_frames);
    copy.string_inputs = syntax_span_syntax_span_map_clone(copy.string_inputs);
    copy.thunks = thunk_list_clone(copy.thunks);
    copy.owners = inline_owner_list_clone(copy.owners);
    copy.instances = instance_list_clone(copy.instances);
    copy.body_instances = slice_instance_list_map_clone(copy.body_instances);
    copy.state_instances = u32_list_clone(copy.state_instances);
    copy.action_instances = u32_list_clone(copy.action_instances);
    copy.curried_args = slice_expr_inline_owner_pair_map_clone(copy.curried_args);
    copy.sibling_captures = slice_expr_map_clone(copy.sibling_captures);
    copy.region_instances = u32_u32_map_clone(copy.region_instances);
    copy.owned = owned_row_list_clone(copy.owned);
    copy.instance_mutations = slice_set_clone(copy.instance_mutations);
    copy.requests = slice_inline_owner_u32_pair_map_clone(copy.requests);
    copy.visit_inputs = size_size_bool_triple_list_clone(copy.visit_inputs);
    copy.early = size_set_clone(copy.early);
    copy.unexpanded = slice_set_clone(copy.unexpanded);
    copy.bodies = u32_set_clone(copy.bodies);
    return copy;
}
bool expanded_equal(const struct expanded *a, const struct expanded *b) {
    return ast_component_equal(&a->root, &b->root) && task_list_equal(a->framed_tasks, b->framed_tasks) && slice_syntax_span_map_equal(a->task_frames, b->task_frames) && syntax_span_syntax_span_map_equal(a->string_inputs, b->string_inputs) && thunk_list_equal(a->thunks, b->thunks) && inline_owner_list_equal(a->owners, b->owners) && instance_list_equal(a->instances, b->instances) && slice_instance_list_map_equal(a->body_instances, b->body_instances) && u32_list_equal(a->state_instances, b->state_instances) && u32_list_equal(a->action_instances, b->action_instances) && slice_expr_inline_owner_pair_map_equal(a->curried_args, b->curried_args) && slice_expr_map_equal(a->sibling_captures, b->sibling_captures) && u32_u32_map_equal(a->region_instances, b->region_instances) && owned_row_list_equal(a->owned, b->owned) && slice_set_equal(a->instance_mutations, b->instance_mutations) && slice_inline_owner_u32_pair_map_equal(a->requests, b->requests) && size_size_bool_triple_list_equal(a->visit_inputs, b->visit_inputs) && size_set_equal(a->early, b->early) && slice_set_equal(a->unexpanded, b->unexpanded) && u32_set_equal(a->bodies, b->bodies) && a->decided_arms == b->decided_arms && a->folded_arms == b->folded_arms && a->owning_arms == b->owning_arms && a->too_large == b->too_large;
}
int expanded_compare(const struct expanded *a, const struct expanded *b) {
    int order = ast_component_compare(&a->root, &b->root);
    if (!order) order = task_list_compare(a->framed_tasks, b->framed_tasks);
    if (!order) order = slice_syntax_span_map_compare(a->task_frames, b->task_frames);
    if (!order) order = syntax_span_syntax_span_map_compare(a->string_inputs, b->string_inputs);
    if (!order) order = thunk_list_compare(a->thunks, b->thunks);
    if (!order) order = inline_owner_list_compare(a->owners, b->owners);
    if (!order) order = instance_list_compare(a->instances, b->instances);
    if (!order) order = slice_instance_list_map_compare(a->body_instances, b->body_instances);
    if (!order) order = u32_list_compare(a->state_instances, b->state_instances);
    if (!order) order = u32_list_compare(a->action_instances, b->action_instances);
    if (!order) order = slice_expr_inline_owner_pair_map_compare(a->curried_args, b->curried_args);
    if (!order) order = slice_expr_map_compare(a->sibling_captures, b->sibling_captures);
    if (!order) order = u32_u32_map_compare(a->region_instances, b->region_instances);
    if (!order) order = owned_row_list_compare(a->owned, b->owned);
    if (!order) order = slice_set_compare(a->instance_mutations, b->instance_mutations);
    if (!order) order = slice_inline_owner_u32_pair_map_compare(a->requests, b->requests);
    if (!order) order = size_size_bool_triple_list_compare(a->visit_inputs, b->visit_inputs);
    if (!order) order = size_set_compare(a->early, b->early);
    if (!order) order = slice_set_compare(a->unexpanded, b->unexpanded);
    if (!order) order = u32_set_compare(a->bodies, b->bodies);
    if (!order) order = (a->decided_arms > b->decided_arms) - (a->decided_arms < b->decided_arms);
    if (!order) order = (a->folded_arms > b->folded_arms) - (a->folded_arms < b->folded_arms);
    if (!order) order = (a->owning_arms > b->owning_arms) - (a->owning_arms < b->owning_arms);
    return order ? order : (a->too_large > b->too_large) - (a->too_large < b->too_large);
}
struct owned_row owned_row_clone(const struct owned_row *x) {
    struct owned_row copy = *x;
    copy.shown = expr_option_clone(copy.shown);
    return copy;
}
bool owned_row_equal(const struct owned_row *a, const struct owned_row *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->component, b->component) && syntax_span_equal(a->span, b->span) && expr_option_equal(a->shown, b->shown);
}
int owned_row_compare(const struct owned_row *a, const struct owned_row *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->component, b->component);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : expr_option_compare(a->shown, b->shown);
}
struct inline_owner inline_owner_clone(struct inline_owner x) {
    return x;
}
bool inline_owner_equal(struct inline_owner a, struct inline_owner b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case INLINE_OWNER_ARM:
        return a.arm.tag == b.arm.tag && a.arm.arm == b.arm.arm;
    default:
        return true;
    }
}
int inline_owner_compare(struct inline_owner a, struct inline_owner b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case INLINE_OWNER_ARM: {
        int order = (a.arm.tag > b.arm.tag) - (a.arm.tag < b.arm.tag);
        return order ? order : (a.arm.arm > b.arm.arm) - (a.arm.arm < b.arm.arm);
    }
    default:
        return 0;
    }
}
struct thunk thunk_clone(const struct thunk *x) {
    struct thunk copy = *x;
    copy.expr = expr_clone(&copy.expr);
    return copy;
}
bool thunk_equal(const struct thunk *a, const struct thunk *b) {
    return slice_equal(a->name, b->name) && expr_equal(&a->expr, &b->expr) && inline_owner_equal(a->owner, b->owner) && a->instance == b->instance && syntax_span_equal(a->span, b->span);
}
int thunk_compare(const struct thunk *a, const struct thunk *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = expr_compare(&a->expr, &b->expr);
    if (!order) order = inline_owner_compare(a->owner, b->owner);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct instance instance_clone(const struct instance *x) {
    return *x;
}
bool instance_equal(const struct instance *a, const struct instance *b) {
    return slice_equal(a->component, b->component) && u32_option_equal(a->parent, b->parent) && syntax_span_equal(a->call, b->call) && syntax_span_option_equal(a->span, b->span);
}
int instance_compare(const struct instance *a, const struct instance *b) {
    int order = slice_compare(a->component, b->component);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = syntax_span_compare(a->call, b->call);
    return order ? order : syntax_span_option_compare(a->span, b->span);
}
struct syntax_span_type_expr_ref_map syntax_span_type_expr_ref_map_clone(struct syntax_span_type_expr_ref_map x) {
    struct syntax_span_type_expr_ref_map copy = COPY(x);
    return copy;
}
bool syntax_span_type_expr_ref_map_equal(struct syntax_span_type_expr_ref_map a, struct syntax_span_type_expr_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && type_expr_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int syntax_span_type_expr_ref_map_compare(struct syntax_span_type_expr_ref_map a, struct syntax_span_type_expr_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : type_expr_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shared_reads_reader_set shared_reads_reader_set_clone(struct shared_reads_reader_set x) {
    struct shared_reads_reader_set copy = COPY(x);
    return copy;
}
bool shared_reads_reader_set_equal(struct shared_reads_reader_set a, struct shared_reads_reader_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shared_reads_reader_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int shared_reads_reader_set_compare(struct shared_reads_reader_set a, struct shared_reads_reader_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shared_reads_reader_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shared_reads_reader_set_option shared_reads_reader_set_option_clone(struct shared_reads_reader_set_option x) {
    struct shared_reads_reader_set_option copy = x;
    if (copy.some) copy.value = shared_reads_reader_set_clone(copy.value);
    return copy;
}
bool shared_reads_reader_set_option_equal(struct shared_reads_reader_set_option a, struct shared_reads_reader_set_option b) {
    return a.some == b.some && (!a.some || shared_reads_reader_set_equal(a.value, b.value));
}
int shared_reads_reader_set_option_compare(struct shared_reads_reader_set_option a, struct shared_reads_reader_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shared_reads_reader_set_compare(a.value, b.value);
}
struct slice_ast_binding_ref_expr_pair_list_shared_map slice_ast_binding_ref_expr_pair_list_shared_map_clone(struct slice_ast_binding_ref_expr_pair_list_shared_map x) {
    struct slice_ast_binding_ref_expr_pair_list_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool slice_ast_binding_ref_expr_pair_list_shared_map_equal(struct slice_ast_binding_ref_expr_pair_list_shared_map a, struct slice_ast_binding_ref_expr_pair_list_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && ast_binding_ref_expr_pair_list_equal((*a.at[i].value), (*b.at[i].value)))))) return false;
    return true;
}
int slice_ast_binding_ref_expr_pair_list_shared_map_compare(struct slice_ast_binding_ref_expr_pair_list_shared_map a, struct slice_ast_binding_ref_expr_pair_list_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : ast_binding_ref_expr_pair_list_compare((*a.at[i].value), (*b.at[i].value)));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct provided_list provided_list_clone(struct provided_list x) {
    struct provided_list copy = COPY(x);
    EACH (item, copy) *item = provided_clone(item);
    return copy;
}
bool provided_list_equal(struct provided_list a, struct provided_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(provided_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int provided_list_compare(struct provided_list a, struct provided_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = provided_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gate_list gate_list_clone(struct gate_list x) {
    struct gate_list copy = COPY(x);
    EACH (item, copy) *item = gate_clone(item);
    return copy;
}
bool gate_list_equal(struct gate_list a, struct gate_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gate_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gate_list_compare(struct gate_list a, struct gate_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gate_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_pair_list slice_expr_pair_list_clone(struct slice_expr_pair_list x) {
    struct slice_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_expr_pair_clone(item);
    return copy;
}
bool slice_expr_pair_list_equal(struct slice_expr_pair_list a, struct slice_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_expr_pair_list_compare(struct slice_expr_pair_list a, struct slice_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_binding_inline_owner_u32_triple_list ast_binding_inline_owner_u32_triple_list_clone(struct ast_binding_inline_owner_u32_triple_list x) {
    struct ast_binding_inline_owner_u32_triple_list copy = COPY(x);
    EACH (item, copy) *item = ast_binding_inline_owner_u32_triple_clone(item);
    return copy;
}
bool ast_binding_inline_owner_u32_triple_list_equal(struct ast_binding_inline_owner_u32_triple_list a, struct ast_binding_inline_owner_u32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_binding_inline_owner_u32_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_binding_inline_owner_u32_triple_list_compare(struct ast_binding_inline_owner_u32_triple_list a, struct ast_binding_inline_owner_u32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_binding_inline_owner_u32_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_action_u32_pair_list ast_action_u32_pair_list_clone(struct ast_action_u32_pair_list x) {
    struct ast_action_u32_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_action_u32_pair_clone(item);
    return copy;
}
bool ast_action_u32_pair_list_equal(struct ast_action_u32_pair_list a, struct ast_action_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_action_u32_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_action_u32_pair_list_compare(struct ast_action_u32_pair_list a, struct ast_action_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_action_u32_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_inline_owner_slice_pair_map slice_inline_owner_slice_pair_map_clone(struct slice_inline_owner_slice_pair_map x) {
    struct slice_inline_owner_slice_pair_map copy = COPY(x);
    return copy;
}
bool slice_inline_owner_slice_pair_map_equal(struct slice_inline_owner_slice_pair_map a, struct slice_inline_owner_slice_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && inline_owner_slice_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_inline_owner_slice_pair_map_compare(struct slice_inline_owner_slice_pair_map a, struct slice_inline_owner_slice_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = inline_owner_slice_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_visit route_visit_clone(const struct route_visit *x) {
    return *x;
}
bool route_visit_equal(const struct route_visit *a, const struct route_visit *b) {
    return slice_equal(a->route, b->route) && slice_equal(a->entry, b->entry) && a->parent_instance == b->parent_instance && a->depth == b->depth;
}
int route_visit_compare(const struct route_visit *a, const struct route_visit *b) {
    int order = slice_compare(a->route, b->route);
    if (!order) order = slice_compare(a->entry, b->entry);
    if (!order) order = (a->parent_instance > b->parent_instance) - (a->parent_instance < b->parent_instance);
    return order ? order : (a->depth > b->depth) - (a->depth < b->depth);
}
struct route_visit_option route_visit_option_clone(struct route_visit_option x) {
    return x;
}
bool route_visit_option_equal(struct route_visit_option a, struct route_visit_option b) {
    return a.some == b.some && (!a.some || route_visit_equal(&a.value, &b.value));
}
int route_visit_option_compare(struct route_visit_option a, struct route_visit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_visit_compare(&a.value, &b.value);
}
struct arms_expansion arms_expansion_clone(struct arms_expansion x) {
    return x;
}
bool arms_expansion_equal(struct arms_expansion a, struct arms_expansion b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ARMS_EXPANSION_PRUNED:
        return a.pruned.owning == b.pruned.owning;
    default:
        return true;
    }
}
int arms_expansion_compare(struct arms_expansion a, struct arms_expansion b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ARMS_EXPANSION_PRUNED: {
        return (a.pruned.owning > b.pruned.owning) - (a.pruned.owning < b.pruned.owning);
    }
    default:
        return 0;
    }
}
struct syntax_span_set syntax_span_set_clone(struct syntax_span_set x) {
    struct syntax_span_set copy = COPY(x);
    return copy;
}
bool syntax_span_set_equal(struct syntax_span_set a, struct syntax_span_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_span_set_compare(struct syntax_span_set a, struct syntax_span_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_syntax_span_pair_set u32_syntax_span_pair_set_clone(struct u32_syntax_span_pair_set x) {
    struct u32_syntax_span_pair_set copy = COPY(x);
    return copy;
}
bool u32_syntax_span_pair_set_equal(struct u32_syntax_span_pair_set a, struct u32_syntax_span_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_syntax_span_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_syntax_span_pair_set_compare(struct u32_syntax_span_pair_set a, struct u32_syntax_span_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_syntax_span_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_size_map syntax_span_size_map_clone(struct syntax_span_size_map x) {
    struct syntax_span_size_map copy = COPY(x);
    return copy;
}
bool syntax_span_size_map_equal(struct syntax_span_size_map a, struct syntax_span_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int syntax_span_size_map_compare(struct syntax_span_size_map a, struct syntax_span_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct copies copies_clone(const struct copies *x) {
    struct copies copy = *x;
    copy.drawn = u32_syntax_span_pair_set_clone(copy.drawn);
    copy.copies = syntax_span_size_map_clone(copy.copies);
    return copy;
}
bool copies_equal(const struct copies *a, const struct copies *b) {
    return u32_syntax_span_pair_set_equal(a->drawn, b->drawn) && syntax_span_size_map_equal(a->copies, b->copies) && a->over == b->over;
}
int copies_compare(const struct copies *a, const struct copies *b) {
    int order = u32_syntax_span_pair_set_compare(a->drawn, b->drawn);
    if (!order) order = syntax_span_size_map_compare(a->copies, b->copies);
    return order ? order : (a->over > b->over) - (a->over < b->over);
}
struct arms_reach arms_reach_clone(const struct arms_reach *x) {
    struct arms_reach copy = *x;
    copy.owning = slice_set_clone(copy.owning);
    copy.busy = slice_set_clone(copy.busy);
    return copy;
}
bool arms_reach_equal(const struct arms_reach *a, const struct arms_reach *b) {
    return slice_set_equal(a->owning, b->owning) && slice_set_equal(a->busy, b->busy);
}
int arms_reach_compare(const struct arms_reach *a, const struct arms_reach *b) {
    int order = slice_set_compare(a->owning, b->owning);
    return order ? order : slice_set_compare(a->busy, b->busy);
}
struct arms_reach_option arms_reach_option_clone(struct arms_reach_option x) {
    struct arms_reach_option copy = x;
    if (copy.some) copy.value = arms_reach_clone(&copy.value);
    return copy;
}
bool arms_reach_option_equal(struct arms_reach_option a, struct arms_reach_option b) {
    return a.some == b.some && (!a.some || arms_reach_equal(&a.value, &b.value));
}
int arms_reach_option_compare(struct arms_reach_option a, struct arms_reach_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return arms_reach_compare(&a.value, &b.value);
}
struct syntax_span_slice_pair_size_size_set_pair_map syntax_span_slice_pair_size_size_set_pair_map_clone(struct syntax_span_slice_pair_size_size_set_pair_map x) {
    struct syntax_span_slice_pair_size_size_set_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_size_set_pair_clone(&item->value);
    }
    return copy;
}
bool syntax_span_slice_pair_size_size_set_pair_map_equal(struct syntax_span_slice_pair_size_size_set_pair_map a, struct syntax_span_slice_pair_size_size_set_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_pair_equal(&a.at[i].key, &b.at[i].key) && size_size_set_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_pair_size_size_set_pair_map_compare(struct syntax_span_slice_pair_size_size_set_pair_map a, struct syntax_span_slice_pair_size_size_set_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = size_size_set_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_error_list syntax_error_list_clone(struct syntax_error_list x) {
    struct syntax_error_list copy = COPY(x);
    return copy;
}
bool syntax_error_list_equal(struct syntax_error_list a, struct syntax_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_error_list_compare(struct syntax_error_list a, struct syntax_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ctx ctx_clone(const struct ctx *x) {
    struct ctx copy = *x;
    copy.string_inputs = syntax_span_type_expr_ref_map_clone(copy.string_inputs);
    copy.clock_readers = shared_reads_reader_set_option_clone(copy.clock_readers);
    copy.hidden_data = slice_list_option_clone(copy.hidden_data);
    copy.component_index = slice_size_map_clone(copy.component_index);
    copy.resolved_derives_cache = slice_ast_binding_ref_expr_pair_list_shared_map_clone(copy.resolved_derives_cache);
    copy.records = slice_set_clone(copy.records);
    copy.discarded_slots = slice_set_clone(copy.discarded_slots);
    copy.path = slice_list_clone(copy.path);
    copy.provides = provided_list_clone(copy.provides);
    copy.fill = SHARE(copy.fill);
    copy.slot_keys = expr_list_clone(copy.slot_keys);
    copy.arms = inline_owner_list_clone(copy.arms);
    copy.gates = gate_list_clone(copy.gates);
    copy.row = copy.row ? BOX(syntax_owned_row_clone(copy.row)) : nullptr;
    copy.binders = slice_list_clone(copy.binders);
    copy.lets = slice_expr_pair_list_clone(copy.lets);
    copy.region_instances = u32_u32_map_clone(copy.region_instances);
    copy.extra_states = ast_binding_inline_owner_u32_triple_list_clone(copy.extra_states);
    copy.thunks = thunk_list_clone(copy.thunks);
    copy.extra_actions = ast_action_u32_pair_list_clone(copy.extra_actions);
    copy.curried_args = slice_expr_inline_owner_pair_map_clone(copy.curried_args);
    copy.sibling_captures = slice_expr_map_clone(copy.sibling_captures);
    copy.extra_resources = resource_decl_list_clone(copy.extra_resources);
    copy.extra_mutations = mutation_decl_list_clone(copy.extra_mutations);
    copy.extra_tasks = task_list_clone(copy.extra_tasks);
    copy.framed_tasks = task_list_clone(copy.framed_tasks);
    copy.task_frames = slice_syntax_span_map_clone(copy.task_frames);
    copy.owned = owned_row_list_clone(copy.owned);
    copy.instance_mutations = slice_set_clone(copy.instance_mutations);
    copy.requests = slice_inline_owner_u32_pair_map_clone(copy.requests);
    copy.visits = slice_inline_owner_slice_pair_map_clone(copy.visits);
    copy.compiled = slice_set_option_clone(copy.compiled);
    copy.unshared = syntax_span_set_clone(copy.unshared);
    copy.shown = slice_set_clone(copy.shown);
    copy.bodies = u32_set_clone(copy.bodies);
    copy.misplaced = syntax_span_set_clone(copy.misplaced);
    copy.parted_slots = slice_set_option_clone(copy.parted_slots);
    copy.copies = copies_clone(&copy.copies);
    copy.reach = arms_reach_option_clone(copy.reach);
    copy.instances = instance_list_clone(copy.instances);
    copy.missing_injects = syntax_span_slice_pair_size_size_set_pair_map_clone(copy.missing_injects);
    copy.errors = syntax_error_list_clone(copy.errors);
    return copy;
}
bool ctx_equal(const struct ctx *a, const struct ctx *b) {
    return syntax_span_type_expr_ref_map_equal(a->string_inputs, b->string_inputs) && shared_reads_reader_set_option_equal(a->clock_readers, b->clock_readers) && slice_list_option_equal(a->hidden_data, b->hidden_data) && (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && slice_size_map_equal(a->component_index, b->component_index) && slice_ast_binding_ref_expr_pair_list_shared_map_equal(a->resolved_derives_cache, b->resolved_derives_cache) && slice_set_equal(a->records, b->records) && slice_set_equal(a->discarded_slots, b->discarded_slots) && (a->counter == b->counter || (a->counter && b->counter && (*a->counter) == (*b->counter))) && a->depth == b->depth && slice_list_equal(a->path, b->path) && a->site_depth == b->site_depth && provided_list_equal(a->provides, b->provides) && (a->fill == b->fill || (a->fill && b->fill && inline_fill_equal(a->fill, b->fill))) && expr_list_equal(a->slot_keys, b->slot_keys) && inline_owner_list_equal(a->arms, b->arms) && gate_list_equal(a->gates, b->gates) && (a->row == b->row || (a->row && b->row && syntax_owned_row_equal(a->row, b->row))) && a->row_blocked == b->row_blocked && a->virtual_panel == b->virtual_panel && slice_list_equal(a->binders, b->binders) && slice_expr_pair_list_equal(a->lets, b->lets) && a->first_root == b->first_root && slice_option_equal(a->declared_router, b->declared_router) && a->tabs == b->tabs && a->next_tag == b->next_tag && u32_u32_map_equal(a->region_instances, b->region_instances) && ast_binding_inline_owner_u32_triple_list_equal(a->extra_states, b->extra_states) && thunk_list_equal(a->thunks, b->thunks) && ast_action_u32_pair_list_equal(a->extra_actions, b->extra_actions) && slice_expr_inline_owner_pair_map_equal(a->curried_args, b->curried_args) && slice_expr_map_equal(a->sibling_captures, b->sibling_captures) && resource_decl_list_equal(a->extra_resources, b->extra_resources) && mutation_decl_list_equal(a->extra_mutations, b->extra_mutations) && task_list_equal(a->extra_tasks, b->extra_tasks) && task_list_equal(a->framed_tasks, b->framed_tasks) && slice_syntax_span_map_equal(a->task_frames, b->task_frames) && owned_row_list_equal(a->owned, b->owned) && slice_set_equal(a->instance_mutations, b->instance_mutations) && slice_inline_owner_u32_pair_map_equal(a->requests, b->requests) && slice_inline_owner_slice_pair_map_equal(a->visits, b->visits) && route_visit_option_equal(a->route_entry, b->route_entry) && a->instance == b->instance && a->capture_callers == b->capture_callers && arms_expansion_equal(a->mode, b->mode) && a->decided_arms == b->decided_arms && a->folded_arms == b->folded_arms && slice_set_option_equal(a->compiled, b->compiled) && a->compiled_sites == b->compiled_sites && syntax_span_set_equal(a->unshared, b->unshared) && slice_set_equal(a->shown, b->shown) && a->copied == b->copied && u32_set_equal(a->bodies, b->bodies) && syntax_span_set_equal(a->misplaced, b->misplaced) && slice_set_option_equal(a->parted_slots, b->parted_slots) && a->sites == b->sites && copies_equal(&a->copies, &b->copies) && a->popover_child == b->popover_child && a->in_element == b->in_element && arms_reach_option_equal(a->reach, b->reach) && instance_list_equal(a->instances, b->instances) && syntax_span_slice_pair_size_size_set_pair_map_equal(a->missing_injects, b->missing_injects) && syntax_error_list_equal(a->errors, b->errors);
}
int ctx_compare(const struct ctx *a, const struct ctx *b) {
    int order = syntax_span_type_expr_ref_map_compare(a->string_inputs, b->string_inputs);
    if (!order) order = shared_reads_reader_set_option_compare(a->clock_readers, b->clock_readers);
    if (!order) order = slice_list_option_compare(a->hidden_data, b->hidden_data);
    if (!order) order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = slice_size_map_compare(a->component_index, b->component_index);
    if (!order) order = slice_ast_binding_ref_expr_pair_list_shared_map_compare(a->resolved_derives_cache, b->resolved_derives_cache);
    if (!order) order = slice_set_compare(a->records, b->records);
    if (!order) order = slice_set_compare(a->discarded_slots, b->discarded_slots);
    if (!order) order = (!a->counter || !b->counter ? !!a->counter - !!b->counter : ((*a->counter) > (*b->counter)) - ((*a->counter) < (*b->counter)));
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = slice_list_compare(a->path, b->path);
    if (!order) order = (a->site_depth > b->site_depth) - (a->site_depth < b->site_depth);
    if (!order) order = provided_list_compare(a->provides, b->provides);
    if (!order) order = (!a->fill || !b->fill ? !!a->fill - !!b->fill : inline_fill_compare(a->fill, b->fill));
    if (!order) order = expr_list_compare(a->slot_keys, b->slot_keys);
    if (!order) order = inline_owner_list_compare(a->arms, b->arms);
    if (!order) order = gate_list_compare(a->gates, b->gates);
    if (!order) order = (!a->row || !b->row ? !!a->row - !!b->row : syntax_owned_row_compare(a->row, b->row));
    if (!order) order = (a->row_blocked > b->row_blocked) - (a->row_blocked < b->row_blocked);
    if (!order) order = (a->virtual_panel > b->virtual_panel) - (a->virtual_panel < b->virtual_panel);
    if (!order) order = slice_list_compare(a->binders, b->binders);
    if (!order) order = slice_expr_pair_list_compare(a->lets, b->lets);
    if (!order) order = (a->first_root > b->first_root) - (a->first_root < b->first_root);
    if (!order) order = slice_option_compare(a->declared_router, b->declared_router);
    if (!order) order = (a->tabs > b->tabs) - (a->tabs < b->tabs);
    if (!order) order = (a->next_tag > b->next_tag) - (a->next_tag < b->next_tag);
    if (!order) order = u32_u32_map_compare(a->region_instances, b->region_instances);
    if (!order) order = ast_binding_inline_owner_u32_triple_list_compare(a->extra_states, b->extra_states);
    if (!order) order = thunk_list_compare(a->thunks, b->thunks);
    if (!order) order = ast_action_u32_pair_list_compare(a->extra_actions, b->extra_actions);
    if (!order) order = slice_expr_inline_owner_pair_map_compare(a->curried_args, b->curried_args);
    if (!order) order = slice_expr_map_compare(a->sibling_captures, b->sibling_captures);
    if (!order) order = resource_decl_list_compare(a->extra_resources, b->extra_resources);
    if (!order) order = mutation_decl_list_compare(a->extra_mutations, b->extra_mutations);
    if (!order) order = task_list_compare(a->extra_tasks, b->extra_tasks);
    if (!order) order = task_list_compare(a->framed_tasks, b->framed_tasks);
    if (!order) order = slice_syntax_span_map_compare(a->task_frames, b->task_frames);
    if (!order) order = owned_row_list_compare(a->owned, b->owned);
    if (!order) order = slice_set_compare(a->instance_mutations, b->instance_mutations);
    if (!order) order = slice_inline_owner_u32_pair_map_compare(a->requests, b->requests);
    if (!order) order = slice_inline_owner_slice_pair_map_compare(a->visits, b->visits);
    if (!order) order = route_visit_option_compare(a->route_entry, b->route_entry);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    if (!order) order = (a->capture_callers > b->capture_callers) - (a->capture_callers < b->capture_callers);
    if (!order) order = arms_expansion_compare(a->mode, b->mode);
    if (!order) order = (a->decided_arms > b->decided_arms) - (a->decided_arms < b->decided_arms);
    if (!order) order = (a->folded_arms > b->folded_arms) - (a->folded_arms < b->folded_arms);
    if (!order) order = slice_set_option_compare(a->compiled, b->compiled);
    if (!order) order = 0;
    if (!order) order = syntax_span_set_compare(a->unshared, b->unshared);
    if (!order) order = slice_set_compare(a->shown, b->shown);
    if (!order) order = (a->copied > b->copied) - (a->copied < b->copied);
    if (!order) order = u32_set_compare(a->bodies, b->bodies);
    if (!order) order = syntax_span_set_compare(a->misplaced, b->misplaced);
    if (!order) order = slice_set_option_compare(a->parted_slots, b->parted_slots);
    if (!order) order = (a->sites > b->sites) - (a->sites < b->sites);
    if (!order) order = copies_compare(&a->copies, &b->copies);
    if (!order) order = (a->popover_child > b->popover_child) - (a->popover_child < b->popover_child);
    if (!order) order = (a->in_element > b->in_element) - (a->in_element < b->in_element);
    if (!order) order = arms_reach_option_compare(a->reach, b->reach);
    if (!order) order = instance_list_compare(a->instances, b->instances);
    if (!order) order = syntax_span_slice_pair_size_size_set_pair_map_compare(a->missing_injects, b->missing_injects);
    return order ? order : syntax_error_list_compare(a->errors, b->errors);
}
struct slice_ast_node_list_map slice_ast_node_list_map_clone(struct slice_ast_node_list_map x) {
    struct slice_ast_node_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = ast_node_list_clone(item->value);
    }
    return copy;
}
bool slice_ast_node_list_map_equal(struct slice_ast_node_list_map a, struct slice_ast_node_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && ast_node_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_ast_node_list_map_compare(struct slice_ast_node_list_map a, struct slice_ast_node_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = ast_node_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resources resources_clone(const struct resources *x) {
    struct resources copy = *x;
    copy.names = slice_slice_map_clone(copy.names);
    copy.row_operation = SHARE(copy.row_operation);
    return copy;
}
bool resources_equal(const struct resources *a, const struct resources *b) {
    return slice_slice_map_equal(a->names, b->names) && (a->row_operation == b->row_operation || (a->row_operation && b->row_operation && slice_option_equal((*a->row_operation), (*b->row_operation))));
}
int resources_compare(const struct resources *a, const struct resources *b) {
    int order = slice_slice_map_compare(a->names, b->names);
    return order ? order : (!a->row_operation || !b->row_operation ? !!a->row_operation - !!b->row_operation : slice_option_compare((*a->row_operation), (*b->row_operation)));
}
struct inline_fill inline_fill_clone(const struct inline_fill *x) {
    struct inline_fill copy = *x;
    copy.nodes = ast_node_list_clone(copy.nodes);
    copy.named = slice_ast_node_list_map_clone(copy.named);
    copy.subst = slice_expr_map_clone(copy.subst);
    copy.resources = resources_clone(&copy.resources);
    copy.value_only = slice_set_clone(copy.value_only);
    copy.exposes = provided_list_clone(copy.exposes);
    copy.outer = SHARE(copy.outer);
    copy.path = slice_list_clone(copy.path);
    return copy;
}
bool inline_fill_equal(const struct inline_fill *a, const struct inline_fill *b) {
    return a->unknown == b->unknown && a->local_ids == b->local_ids && ast_node_list_equal(a->nodes, b->nodes) && slice_ast_node_list_map_equal(a->named, b->named) && slice_expr_map_equal(a->subst, b->subst) && resources_equal(&a->resources, &b->resources) && slice_set_equal(a->value_only, b->value_only) && a->provider_depth == b->provider_depth && provided_list_equal(a->exposes, b->exposes) && (a->outer == b->outer || (a->outer && b->outer && inline_fill_equal(a->outer, b->outer))) && a->instance == b->instance && slice_list_equal(a->path, b->path);
}
int inline_fill_compare(const struct inline_fill *a, const struct inline_fill *b) {
    int order = (a->unknown > b->unknown) - (a->unknown < b->unknown);
    if (!order) order = (a->local_ids > b->local_ids) - (a->local_ids < b->local_ids);
    if (!order) order = ast_node_list_compare(a->nodes, b->nodes);
    if (!order) order = slice_ast_node_list_map_compare(a->named, b->named);
    if (!order) order = slice_expr_map_compare(a->subst, b->subst);
    if (!order) order = resources_compare(&a->resources, &b->resources);
    if (!order) order = slice_set_compare(a->value_only, b->value_only);
    if (!order) order = (a->provider_depth > b->provider_depth) - (a->provider_depth < b->provider_depth);
    if (!order) order = provided_list_compare(a->exposes, b->exposes);
    if (!order) order = (!a->outer || !b->outer ? !!a->outer - !!b->outer : inline_fill_compare(a->outer, b->outer));
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : slice_list_compare(a->path, b->path);
}
struct route_visit_option_option route_visit_option_option_clone(struct route_visit_option_option x) {
    return x;
}
bool route_visit_option_option_equal(struct route_visit_option_option a, struct route_visit_option_option b) {
    return a.some == b.some && (!a.some || route_visit_option_equal(a.value, b.value));
}
int route_visit_option_option_compare(struct route_visit_option_option a, struct route_visit_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_visit_option_compare(a.value, b.value);
}
struct opened opened_clone(const struct opened *x) {
    struct opened copy = *x;
    copy.cond = expr_clone(&copy.cond);
    copy.then = ast_node_list_clone(copy.then);
    copy.otherwise = ast_node_list_clone(copy.otherwise);
    return copy;
}
bool opened_equal(const struct opened *a, const struct opened *b) {
    return a->tag == b->tag && expr_equal(&a->cond, &b->cond) && ast_node_list_equal(a->then, b->then) && ast_node_list_equal(a->otherwise, b->otherwise) && route_visit_option_option_equal(a->prev_route, b->prev_route);
}
int opened_compare(const struct opened *a, const struct opened *b) {
    int order = (a->tag > b->tag) - (a->tag < b->tag);
    if (!order) order = expr_compare(&a->cond, &b->cond);
    if (!order) order = ast_node_list_compare(a->then, b->then);
    if (!order) order = ast_node_list_compare(a->otherwise, b->otherwise);
    return order ? order : route_visit_option_option_compare(a->prev_route, b->prev_route);
}
struct cost cost_clone(struct cost x) {
    return x;
}
bool cost_equal(struct cost a, struct cost b) {
    return a.statements == b.statements && a.bindings == b.bindings;
}
int cost_compare(struct cost a, struct cost b) {
    int order = (a.statements > b.statements) - (a.statements < b.statements);
    return order ? order : (a.bindings > b.bindings) - (a.bindings < b.bindings);
}
struct ambiguous ambiguous_clone(const struct ambiguous *x) {
    return *x;
}
bool ambiguous_equal(const struct ambiguous *a, const struct ambiguous *b) {
    return syntax_span_equal(a->span, b->span) && slice_equal(a->name, b->name) && slice_equal(a->what, b->what) && slice_equal(a->owner, b->owner) && syntax_span_equal(a->declared, b->declared);
}
int ambiguous_compare(const struct ambiguous *a, const struct ambiguous *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->what, b->what);
    if (!order) order = slice_compare(a->owner, b->owner);
    return order ? order : syntax_span_compare(a->declared, b->declared);
}
struct size_syntax_span_pair_list size_syntax_span_pair_list_clone(struct size_syntax_span_pair_list x) {
    struct size_syntax_span_pair_list copy = COPY(x);
    return copy;
}
bool size_syntax_span_pair_list_equal(struct size_syntax_span_pair_list a, struct size_syntax_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_syntax_span_pair_list_compare(struct size_syntax_span_pair_list a, struct size_syntax_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calls_budget calls_budget_clone(const struct calls_budget *x) {
    struct calls_budget copy = *x;
    copy.calls = size_syntax_span_pair_list_clone(copy.calls);
    return copy;
}
bool calls_budget_equal(const struct calls_budget *a, const struct calls_budget *b) {
    return a->expand == b->expand && cost_equal(a->cost, b->cost) && size_syntax_span_pair_list_equal(a->calls, b->calls) && syntax_span_option_equal(a->write, b->write);
}
int calls_budget_compare(const struct calls_budget *a, const struct calls_budget *b) {
    int order = (a->expand > b->expand) - (a->expand < b->expand);
    if (!order) order = cost_compare(a->cost, b->cost);
    if (!order) order = size_syntax_span_pair_list_compare(a->calls, b->calls);
    return order ? order : syntax_span_option_compare(a->write, b->write);
}
struct calls_budget_list calls_budget_list_clone(struct calls_budget_list x) {
    struct calls_budget_list copy = COPY(x);
    EACH (item, copy) *item = calls_budget_clone(item);
    return copy;
}
bool calls_budget_list_equal(struct calls_budget_list a, struct calls_budget_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calls_budget_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int calls_budget_list_compare(struct calls_budget_list a, struct calls_budget_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calls_budget_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calls_cx calls_cx_clone(const struct calls_cx *x) {
    struct calls_cx copy = *x;
    copy.actions = ast_action_list_clone(copy.actions);
    copy.named = slice_size_map_clone(copy.named);
    copy.budgets = calls_budget_list_clone(copy.budgets);
    copy.records = slice_set_clone(copy.records);
    copy.errors = syntax_error_list_clone(copy.errors);
    copy.curried_args = slice_set_clone(copy.curried_args);
    return copy;
}
bool calls_cx_equal(const struct calls_cx *a, const struct calls_cx *b) {
    return ast_action_list_equal(a->actions, b->actions) && slice_size_map_equal(a->named, b->named) && calls_budget_list_equal(a->budgets, b->budgets) && a->local == b->local && slice_set_equal(a->records, b->records) && scalar_scalar_pair_equal(a->tags, b->tags) && a->fresh == b->fresh && syntax_error_list_equal(a->errors, b->errors) && slice_set_equal(a->curried_args, b->curried_args);
}
int calls_cx_compare(const struct calls_cx *a, const struct calls_cx *b) {
    int order = ast_action_list_compare(a->actions, b->actions);
    if (!order) order = slice_size_map_compare(a->named, b->named);
    if (!order) order = calls_budget_list_compare(a->budgets, b->budgets);
    if (!order) order = (a->local > b->local) - (a->local < b->local);
    if (!order) order = slice_set_compare(a->records, b->records);
    if (!order) order = scalar_scalar_pair_compare(a->tags, b->tags);
    if (!order) order = (a->fresh > b->fresh) - (a->fresh < b->fresh);
    if (!order) order = syntax_error_list_compare(a->errors, b->errors);
    return order ? order : slice_set_compare(a->curried_args, b->curried_args);
}
struct derives_summary derives_summary_clone(const struct derives_summary *x) {
    struct derives_summary copy = *x;
    switch (copy.kind) {
    case DERIVES_SUMMARY_HEAP:
        copy.heap = u8_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool derives_summary_equal(const struct derives_summary *a, const struct derives_summary *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DERIVES_SUMMARY_INLINE:
        return u8_x32_equal(&a->inline_.bytes, &b->inline_.bytes) && a->inline_.length == b->inline_.length;
    case DERIVES_SUMMARY_HEAP:
        return u8_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int derives_summary_compare(const struct derives_summary *a, const struct derives_summary *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DERIVES_SUMMARY_INLINE: {
        int order = u8_x32_compare(&a->inline_.bytes, &b->inline_.bytes);
        return order ? order : (a->inline_.length > b->inline_.length) - (a->inline_.length < b->inline_.length);
    }
    case DERIVES_SUMMARY_HEAP: {
        return u8_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct derives_summary_list derives_summary_list_clone(struct derives_summary_list x) {
    struct derives_summary_list copy = COPY(x);
    EACH (item, copy) *item = derives_summary_clone(item);
    return copy;
}
bool derives_summary_list_equal(struct derives_summary_list a, struct derives_summary_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(derives_summary_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int derives_summary_list_compare(struct derives_summary_list a, struct derives_summary_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = derives_summary_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct derives_cx derives_cx_clone(const struct derives_cx *x) {
    struct derives_cx copy = *x;
    copy.indices = slice_size_map_clone(copy.indices);
    copy.names = slice_list_clone(copy.names);
    copy.bodies = expr_list_clone(copy.bodies);
    copy.summaries = derives_summary_list_clone(copy.summaries);
    copy.rank = size_list_clone(copy.rank);
    return copy;
}
bool derives_cx_equal(const struct derives_cx *a, const struct derives_cx *b) {
    return slice_equal(a->component, b->component) && slice_size_map_equal(a->indices, b->indices) && slice_list_equal(a->names, b->names) && expr_list_equal(a->bodies, b->bodies) && derives_summary_list_equal(a->summaries, b->summaries) && size_list_equal(a->rank, b->rank) && a->resolve == b->resolve;
}
int derives_cx_compare(const struct derives_cx *a, const struct derives_cx *b) {
    int order = slice_compare(a->component, b->component);
    if (!order) order = slice_size_map_compare(a->indices, b->indices);
    if (!order) order = slice_list_compare(a->names, b->names);
    if (!order) order = expr_list_compare(a->bodies, b->bodies);
    if (!order) order = derives_summary_list_compare(a->summaries, b->summaries);
    if (!order) order = size_list_compare(a->rank, b->rank);
    return order ? order : (a->resolve > b->resolve) - (a->resolve < b->resolve);
}
struct syntax_owned_row syntax_owned_row_clone(const struct syntax_owned_row *x) {
    struct syntax_owned_row copy = *x;
    copy.each = resource_each_clone(&copy.each);
    return copy;
}
bool syntax_owned_row_equal(const struct syntax_owned_row *a, const struct syntax_owned_row *b) {
    return resource_each_equal(&a->each, &b->each) && slice_option_equal(a->index, b->index);
}
int syntax_owned_row_compare(const struct syntax_owned_row *a, const struct syntax_owned_row *b) {
    int order = resource_each_compare(&a->each, &b->each);
    return order ? order : slice_option_compare(a->index, b->index);
}
struct gate gate_clone(const struct gate *x) {
    struct gate copy = *x;
    switch (copy.kind) {
    case GATE_SHOWN:
        copy.shown = expr_clone(&copy.shown);
        break;
    default:
        break;
    }
    return copy;
}
bool gate_equal(const struct gate *a, const struct gate *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GATE_SHOWN:
        return expr_equal(&a->shown, &b->shown);
    default:
        return true;
    }
}
int gate_compare(const struct gate *a, const struct gate *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GATE_SHOWN: {
        return expr_compare(&a->shown, &b->shown);
    }
    default:
        return 0;
    }
}
struct attr_value attr_value_clone(const struct attr_value *x) {
    struct attr_value copy = *x;
    switch (copy.kind) {
    case ATTR_VALUE_ATTRIBUTE_CALL:
        copy.attribute_call.args = expr_list_clone(copy.attribute_call.args);
        break;
    default:
        break;
    }
    return copy;
}
bool attr_value_equal(const struct attr_value *a, const struct attr_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ATTR_VALUE_CLASS_CHOICE:
        return (a->class_choice == b->class_choice || (a->class_choice && b->class_choice && expr_equal(a->class_choice, b->class_choice)));
    case ATTR_VALUE_ATTRIBUTE_CALL:
        return slice_equal(a->attribute_call.name, b->attribute_call.name) && expr_list_equal(a->attribute_call.args, b->attribute_call.args) && syntax_span_equal(a->attribute_call.span, b->attribute_call.span);
    case ATTR_VALUE_VALUE:
        return (a->value == b->value || (a->value && b->value && expr_equal(a->value, b->value)));
    default:
        return true;
    }
}
int attr_value_compare(const struct attr_value *a, const struct attr_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ATTR_VALUE_CLASS_CHOICE: {
        return (!a->class_choice || !b->class_choice ? !!a->class_choice - !!b->class_choice : expr_compare(a->class_choice, b->class_choice));
    }
    case ATTR_VALUE_ATTRIBUTE_CALL: {
        int order = slice_compare(a->attribute_call.name, b->attribute_call.name);
        if (!order) order = expr_list_compare(a->attribute_call.args, b->attribute_call.args);
        return order ? order : syntax_span_compare(a->attribute_call.span, b->attribute_call.span);
    }
    case ATTR_VALUE_VALUE: {
        return (!a->value || !b->value ? !!a->value - !!b->value : expr_compare(a->value, b->value));
    }
    default:
        return 0;
    }
}
struct subst_replacement subst_replacement_clone(const struct subst_replacement *x) {
    return *x;
}
bool subst_replacement_equal(const struct subst_replacement *a, const struct subst_replacement *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SUBST_REPLACEMENT_NAME:
        return slice_equal(a->name, b->name);
    case SUBST_REPLACEMENT_EXPR:
        return (a->expr == b->expr || (a->expr && b->expr && expr_equal(a->expr, b->expr)));
    default:
        return true;
    }
}
int subst_replacement_compare(const struct subst_replacement *a, const struct subst_replacement *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SUBST_REPLACEMENT_NAME: {
        return slice_compare(a->name, b->name);
    }
    case SUBST_REPLACEMENT_EXPR: {
        return (!a->expr || !b->expr ? !!a->expr - !!b->expr : expr_compare(a->expr, b->expr));
    }
    default:
        return 0;
    }
}
struct slice_expr_map_option slice_expr_map_option_clone(struct slice_expr_map_option x) {
    struct slice_expr_map_option copy = x;
    if (copy.some) copy.value = slice_expr_map_clone(copy.value);
    return copy;
}
bool slice_expr_map_option_equal(struct slice_expr_map_option a, struct slice_expr_map_option b) {
    return a.some == b.some && (!a.some || slice_expr_map_equal(a.value, b.value));
}
int slice_expr_map_option_compare(struct slice_expr_map_option a, struct slice_expr_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_expr_map_compare(a.value, b.value);
}
struct subst_expr subst_expr_clone(const struct subst_expr *x) {
    struct subst_expr copy = *x;
    copy.map = slice_expr_map_clone(copy.map);
    copy.free = slice_set_option_clone(copy.free);
    copy.binders = slice_slice_option_pair_list_clone(copy.binders);
    copy.value_only = slice_set_clone(copy.value_only);
    copy.records = slice_set_clone(copy.records);
    copy.callee = slice_expr_map_option_clone(copy.callee);
    return copy;
}
bool subst_expr_equal(const struct subst_expr *a, const struct subst_expr *b) {
    return slice_expr_map_equal(a->map, b->map) && slice_set_option_equal(a->free, b->free) && slice_slice_option_pair_list_equal(a->binders, b->binders) && a->calls == b->calls && slice_set_equal(a->value_only, b->value_only) && slice_set_equal(a->records, b->records) && slice_expr_map_option_equal(a->callee, b->callee) && (a->resources == b->resources || (a->resources && b->resources && resources_equal(a->resources, b->resources)));
}
int subst_expr_compare(const struct subst_expr *a, const struct subst_expr *b) {
    int order = slice_expr_map_compare(a->map, b->map);
    if (!order) order = slice_set_option_compare(a->free, b->free);
    if (!order) order = slice_slice_option_pair_list_compare(a->binders, b->binders);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    if (!order) order = slice_set_compare(a->value_only, b->value_only);
    if (!order) order = slice_set_compare(a->records, b->records);
    if (!order) order = slice_expr_map_option_compare(a->callee, b->callee);
    return order ? order : (!a->resources || !b->resources ? !!a->resources - !!b->resources : resources_compare(a->resources, b->resources));
}
struct subst_slice subst_slice_clone(const struct subst_slice *x) {
    struct subst_slice copy = *x;
    copy.map = slice_slice_map_clone(copy.map);
    copy.free = slice_set_option_clone(copy.free);
    copy.binders = slice_slice_option_pair_list_clone(copy.binders);
    copy.value_only = slice_set_clone(copy.value_only);
    copy.records = slice_set_clone(copy.records);
    copy.callee = slice_slice_map_option_clone(copy.callee);
    return copy;
}
bool subst_slice_equal(const struct subst_slice *a, const struct subst_slice *b) {
    return slice_slice_map_equal(a->map, b->map) && slice_set_option_equal(a->free, b->free) && slice_slice_option_pair_list_equal(a->binders, b->binders) && a->calls == b->calls && slice_set_equal(a->value_only, b->value_only) && slice_set_equal(a->records, b->records) && slice_slice_map_option_equal(a->callee, b->callee) && (a->resources == b->resources || (a->resources && b->resources && resources_equal(a->resources, b->resources)));
}
int subst_slice_compare(const struct subst_slice *a, const struct subst_slice *b) {
    int order = slice_slice_map_compare(a->map, b->map);
    if (!order) order = slice_set_option_compare(a->free, b->free);
    if (!order) order = slice_slice_option_pair_list_compare(a->binders, b->binders);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    if (!order) order = slice_set_compare(a->value_only, b->value_only);
    if (!order) order = slice_set_compare(a->records, b->records);
    if (!order) order = slice_slice_map_option_compare(a->callee, b->callee);
    return order ? order : (!a->resources || !b->resources ? !!a->resources - !!b->resources : resources_compare(a->resources, b->resources));
}
struct use_node_origin use_node_origin_clone(struct use_node_origin x) {
    return x;
}
bool use_node_origin_equal(struct use_node_origin a, struct use_node_origin b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case USE_NODE_ORIGIN_SLOT:
        return a.slot == b.slot;
    default:
        return true;
    }
}
int use_node_origin_compare(struct use_node_origin a, struct use_node_origin b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case USE_NODE_ORIGIN_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    default:
        return 0;
    }
}
struct provided provided_clone(const struct provided *x) {
    struct provided copy = *x;
    copy.value = expr_clone(&copy.value);
    return copy;
}
bool provided_equal(const struct provided *a, const struct provided *b) {
    return slice_equal(a->name, b->name) && expr_equal(&a->value, &b->value) && use_node_origin_equal(a->origin, b->origin);
}
int provided_compare(const struct provided *a, const struct provided *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = expr_compare(&a->value, &b->value);
    return order ? order : use_node_origin_compare(a->origin, b->origin);
}
struct use_node_prepared use_node_prepared_clone(const struct use_node_prepared *x) {
    struct use_node_prepared copy = *x;
    copy.view = ast_node_list_clone(copy.view);
    copy.subst = slice_expr_map_clone(copy.subst);
    copy.resources = resources_clone(&copy.resources);
    copy.value_only = slice_set_clone(copy.value_only);
    copy.fill = SHARE(copy.fill);
    copy.provides = provided_list_clone(copy.provides);
    return copy;
}
bool use_node_prepared_equal(const struct use_node_prepared *a, const struct use_node_prepared *b) {
    return ast_node_list_equal(a->view, b->view) && slice_expr_map_equal(a->subst, b->subst) && resources_equal(&a->resources, &b->resources) && slice_set_equal(a->value_only, b->value_only) && (a->fill == b->fill || (a->fill && b->fill && inline_fill_equal(a->fill, b->fill))) && a->instance == b->instance && provided_list_equal(a->provides, b->provides);
}
int use_node_prepared_compare(const struct use_node_prepared *a, const struct use_node_prepared *b) {
    int order = ast_node_list_compare(a->view, b->view);
    if (!order) order = slice_expr_map_compare(a->subst, b->subst);
    if (!order) order = resources_compare(&a->resources, &b->resources);
    if (!order) order = slice_set_compare(a->value_only, b->value_only);
    if (!order) order = (!a->fill || !b->fill ? !!a->fill - !!b->fill : inline_fill_compare(a->fill, b->fill));
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : provided_list_compare(a->provides, b->provides);
}
struct shared_reads_reader shared_reads_reader_clone(struct shared_reads_reader x) {
    return x;
}
bool shared_reads_reader_equal(struct shared_reads_reader a, struct shared_reads_reader b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SHARED_READS_READER_CALL:
        return slice_equal(a.call, b.call);
    case SHARED_READS_READER_DERIVE:
        return slice_equal(a.derive, b.derive);
    default:
        return true;
    }
}
int shared_reads_reader_compare(struct shared_reads_reader a, struct shared_reads_reader b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SHARED_READS_READER_CALL: {
        return slice_compare(a.call, b.call);
    }
    case SHARED_READS_READER_DERIVE: {
        return slice_compare(a.derive, b.derive);
    }
    default:
        return 0;
    }
}
struct element_attrs element_attrs_clone(const struct element_attrs *x) {
    struct element_attrs copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    return copy;
}
bool element_attrs_equal(const struct element_attrs *a, const struct element_attrs *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && a->nav_key == b->nav_key && a->tabpanel == b->tabpanel && a->virtualized == b->virtualized;
}
int element_attrs_compare(const struct element_attrs *a, const struct element_attrs *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = (a->nav_key > b->nav_key) - (a->nav_key < b->nav_key);
    if (!order) order = (a->tabpanel > b->tabpanel) - (a->tabpanel < b->tabpanel);
    return order ? order : (a->virtualized > b->virtualized) - (a->virtualized < b->virtualized);
}
struct raw_token raw_token_clone(struct raw_token x) {
    return x;
}
bool raw_token_equal(struct raw_token a, struct raw_token b) {
    return a.kind == b.kind && a.start == b.start && a.end == b.end && a.line == b.line && a.col == b.col;
}
int raw_token_compare(struct raw_token a, struct raw_token b) {
    int order = (a.kind > b.kind) - (a.kind < b.kind);
    if (!order) order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.end > b.end) - (a.end < b.end);
    if (!order) order = (a.line > b.line) - (a.line < b.line);
    return order ? order : (a.col > b.col) - (a.col < b.col);
}
struct token_kind token_kind_clone(const struct token_kind *x) {
    return *x;
}
bool token_kind_equal(const struct token_kind *a, const struct token_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TOKEN_KIND_IDENT:
        return slice_equal(a->ident, b->ident);
    case TOKEN_KIND_NUMBER:
        return a->number == b->number;
    case TOKEN_KIND_UNIT:
        return a->unit.value == b->unit.value && slice_equal(a->unit.unit, b->unit.unit);
    case TOKEN_KIND_STR:
        return slice_equal(a->str, b->str);
    case TOKEN_KIND_TEMPLATE:
        return slice_equal(a->template, b->template);
    case TOKEN_KIND_PUNCT:
        return slice_equal(a->punct, b->punct);
    default:
        return true;
    }
}
int token_kind_compare(const struct token_kind *a, const struct token_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TOKEN_KIND_IDENT: {
        return slice_compare(a->ident, b->ident);
    }
    case TOKEN_KIND_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case TOKEN_KIND_UNIT: {
        int order = (a->unit.value > b->unit.value) - (a->unit.value < b->unit.value);
        return order ? order : slice_compare(a->unit.unit, b->unit.unit);
    }
    case TOKEN_KIND_STR: {
        return slice_compare(a->str, b->str);
    }
    case TOKEN_KIND_TEMPLATE: {
        return slice_compare(a->template, b->template);
    }
    case TOKEN_KIND_PUNCT: {
        return slice_compare(a->punct, b->punct);
    }
    default:
        return 0;
    }
}
struct lexer_token lexer_token_clone(const struct lexer_token *x) {
    return *x;
}
bool lexer_token_equal(const struct lexer_token *a, const struct lexer_token *b) {
    return token_kind_equal(&a->kind, &b->kind) && syntax_span_equal(a->span, b->span) && u32_option_equal(a->raw_idx, b->raw_idx);
}
int lexer_token_compare(const struct lexer_token *a, const struct lexer_token *b) {
    int order = token_kind_compare(&a->kind, &b->kind);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : u32_option_compare(a->raw_idx, b->raw_idx);
}
struct lex_error lex_error_clone(const struct lex_error *x) {
    return *x;
}
bool lex_error_equal(const struct lex_error *a, const struct lex_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span);
}
int lex_error_compare(const struct lex_error *a, const struct lex_error *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct nest nest_clone(struct nest x) {
    return x;
}
bool nest_equal(struct nest a, struct nest b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case NEST_EXPR:
        return a.expr == b.expr;
    default:
        return true;
    }
}
int nest_compare(struct nest a, struct nest b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case NEST_EXPR: {
        return (a.expr > b.expr) - (a.expr < b.expr);
    }
    default:
        return 0;
    }
}
struct handler_switch handler_switch_clone(struct handler_switch x) {
    return x;
}
bool handler_switch_equal(struct handler_switch a, struct handler_switch b) {
    return (a.condition == b.condition || (a.condition && b.condition && expr_equal(a.condition, b.condition))) && a.off == b.off;
}
int handler_switch_compare(struct handler_switch a, struct handler_switch b) {
    int order = (!a.condition || !b.condition ? !!a.condition - !!b.condition : expr_compare(a.condition, b.condition));
    return order ? order : (a.off > b.off) - (a.off < b.off);
}
struct splice splice_clone(const struct splice *x) {
    return *x;
}
bool splice_equal(const struct splice *a, const struct splice *b) {
    return a->states == b->states && a->persist == b->persist && a->derives == b->derives && a->resources == b->resources && a->mutations == b->mutations && a->actions == b->actions && a->tasks == b->tasks && a->sequences == b->sequences;
}
int splice_compare(const struct splice *a, const struct splice *b) {
    int order = (a->states > b->states) - (a->states < b->states);
    if (!order) order = (a->persist > b->persist) - (a->persist < b->persist);
    if (!order) order = (a->derives > b->derives) - (a->derives < b->derives);
    if (!order) order = (a->resources > b->resources) - (a->resources < b->resources);
    if (!order) order = (a->mutations > b->mutations) - (a->mutations < b->mutations);
    if (!order) order = (a->actions > b->actions) - (a->actions < b->actions);
    if (!order) order = (a->tasks > b->tasks) - (a->tasks < b->tasks);
    return order ? order : (a->sequences > b->sequences) - (a->sequences < b->sequences);
}
struct members_line members_line_clone(const struct members_line *x) {
    return *x;
}
bool members_line_equal(const struct members_line *a, const struct members_line *b) {
    return slice_equal(a->path, b->path) && splice_equal(&a->at, &b->at) && syntax_span_equal(a->span, b->span);
}
int members_line_compare(const struct members_line *a, const struct members_line *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = splice_compare(&a->at, &b->at);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct syntax_error syntax_error_clone(const struct syntax_error *x) {
    return *x;
}
bool syntax_error_equal(const struct syntax_error *a, const struct syntax_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span);
}
int syntax_error_compare(const struct syntax_error *a, const struct syntax_error *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct deferred deferred_clone(const struct deferred *x) {
    return *x;
}
bool deferred_equal(const struct deferred *a, const struct deferred *b) {
    return slice_equal(a->name, b->name) && a->if_action == b->if_action && a->in_block == b->in_block && syntax_error_equal(&a->error, &b->error);
}
int deferred_compare(const struct deferred *a, const struct deferred *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->if_action > b->if_action) - (a->if_action < b->if_action);
    if (!order) order = (a->in_block > b->in_block) - (a->in_block < b->in_block);
    return order ? order : syntax_error_compare(&a->error, &b->error);
}
struct midi_step midi_step_clone(const struct midi_step *x) {
    struct midi_step copy = *x;
    switch (copy.kind) {
    case MIDI_STEP_PREFER:
        copy.prefer.inputs = slice_list_option_clone(copy.prefer.inputs);
        copy.prefer.outputs = slice_list_option_clone(copy.prefer.outputs);
        break;
    case MIDI_STEP_TAP:
        copy.tap.data = u8_list_clone(copy.tap.data);
        break;
    case MIDI_STEP_EXPECT:
        copy.expect.data = u8_list_clone(copy.expect.data);
        break;
    default:
        break;
    }
    return copy;
}
bool midi_step_equal(const struct midi_step *a, const struct midi_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MIDI_STEP_PREFER:
        return slice_option_equal(a->prefer.state, b->prefer.state) && slice_list_option_equal(a->prefer.inputs, b->prefer.inputs) && slice_list_option_equal(a->prefer.outputs, b->prefer.outputs);
    case MIDI_STEP_TAP:
        return slice_equal(a->tap.input, b->tap.input) && u8_list_equal(a->tap.data, b->tap.data);
    case MIDI_STEP_TAP_CLOCK:
        return slice_equal(a->tap_clock.input, b->tap_clock.input) && a->tap_clock.bpm == b->tap_clock.bpm && a->tap_clock.ms == b->tap_clock.ms;
    case MIDI_STEP_EXPECT:
        return slice_equal(a->expect.output, b->expect.output) && u8_list_equal(a->expect.data, b->expect.data) && f64_option_equal(a->expect.at, b->expect.at) && a->expect.present == b->expect.present;
    default:
        return true;
    }
}
int midi_step_compare(const struct midi_step *a, const struct midi_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MIDI_STEP_PREFER: {
        int order = slice_option_compare(a->prefer.state, b->prefer.state);
        if (!order) order = slice_list_option_compare(a->prefer.inputs, b->prefer.inputs);
        return order ? order : slice_list_option_compare(a->prefer.outputs, b->prefer.outputs);
    }
    case MIDI_STEP_TAP: {
        int order = slice_compare(a->tap.input, b->tap.input);
        return order ? order : u8_list_compare(a->tap.data, b->tap.data);
    }
    case MIDI_STEP_TAP_CLOCK: {
        int order = slice_compare(a->tap_clock.input, b->tap_clock.input);
        if (!order) order = (a->tap_clock.bpm > b->tap_clock.bpm) - (a->tap_clock.bpm < b->tap_clock.bpm);
        return order ? order : (a->tap_clock.ms > b->tap_clock.ms) - (a->tap_clock.ms < b->tap_clock.ms);
    }
    case MIDI_STEP_EXPECT: {
        int order = slice_compare(a->expect.output, b->expect.output);
        if (!order) order = u8_list_compare(a->expect.data, b->expect.data);
        if (!order) order = f64_option_compare(a->expect.at, b->expect.at);
        return order ? order : (a->expect.present > b->expect.present) - (a->expect.present < b->expect.present);
    }
    default:
        return 0;
    }
}
struct migrate_edit migrate_edit_clone(const struct migrate_edit *x) {
    return *x;
}
bool migrate_edit_equal(const struct migrate_edit *a, const struct migrate_edit *b) {
    return syntax_span_equal(a->start, b->start) && syntax_span_equal(a->end, b->end) && slice_equal(a->text, b->text);
}
int migrate_edit_compare(const struct migrate_edit *a, const struct migrate_edit *b) {
    int order = syntax_span_compare(a->start, b->start);
    if (!order) order = syntax_span_compare(a->end, b->end);
    return order ? order : slice_compare(a->text, b->text);
}
struct press_owner press_owner_clone(const struct press_owner *x) {
    struct press_owner copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.positional = expr_list_clone(copy.positional);
    return copy;
}
bool press_owner_equal(const struct press_owner *a, const struct press_owner *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && expr_list_equal(a->positional, b->positional) && syntax_span_equal(a->span, b->span) && a->unsupported == b->unsupported && slice_option_equal(a->style, b->style);
}
int press_owner_compare(const struct press_owner *a, const struct press_owner *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = expr_list_compare(a->positional, b->positional);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->unsupported > b->unsupported) - (a->unsupported < b->unsupported);
    return order ? order : slice_option_compare(a->style, b->style);
}
struct platform_words_list platform_words_list_clone(struct platform_words_list x) {
    struct platform_words_list copy = COPY(x);
    EACH (item, copy) *item = platform_words_clone(item);
    return copy;
}
bool platform_words_list_equal(struct platform_words_list a, struct platform_words_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(platform_words_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int platform_words_list_compare(struct platform_words_list a, struct platform_words_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = platform_words_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_decl module_decl_clone(const struct module_decl *x) {
    struct module_decl copy = *x;
    copy.options = ast_field_list_clone(copy.options);
    copy.words = platform_words_list_clone(copy.words);
    copy.answers = type_expr_option_clone(copy.answers);
    copy.args = type_expr_list_clone(copy.args);
    return copy;
}
bool module_decl_equal(const struct module_decl *a, const struct module_decl *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->declared, b->declared) && slice_equal(a->package, b->package) && slice_equal(a->extension, b->extension) && a->kind == b->kind && ast_field_list_equal(a->options, b->options) && platform_words_list_equal(a->words, b->words) && type_expr_option_equal(a->answers, b->answers) && type_expr_list_equal(a->args, b->args) && slice_equal(a->raised, b->raised) && a->hold == b->hold && a->budget == b->budget && slice_option_equal(a->handler, b->handler) && a->live == b->live && slice_equal(a->request, b->request) && slice_option_equal(a->sync, b->sync) && a->data_only == b->data_only && a->imported == b->imported && a->view_only == b->view_only && slice_option_equal(a->command_view, b->command_view) && slice_equal(a->substitute, b->substitute) && syntax_span_equal(a->span, b->span);
}
int module_decl_compare(const struct module_decl *a, const struct module_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->declared, b->declared);
    if (!order) order = slice_compare(a->package, b->package);
    if (!order) order = slice_compare(a->extension, b->extension);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = ast_field_list_compare(a->options, b->options);
    if (!order) order = platform_words_list_compare(a->words, b->words);
    if (!order) order = type_expr_option_compare(a->answers, b->answers);
    if (!order) order = type_expr_list_compare(a->args, b->args);
    if (!order) order = slice_compare(a->raised, b->raised);
    if (!order) order = (a->hold > b->hold) - (a->hold < b->hold);
    if (!order) order = (a->budget > b->budget) - (a->budget < b->budget);
    if (!order) order = slice_option_compare(a->handler, b->handler);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = slice_compare(a->request, b->request);
    if (!order) order = slice_option_compare(a->sync, b->sync);
    if (!order) order = (a->data_only > b->data_only) - (a->data_only < b->data_only);
    if (!order) order = (a->imported > b->imported) - (a->imported < b->imported);
    if (!order) order = (a->view_only > b->view_only) - (a->view_only < b->view_only);
    if (!order) order = slice_option_compare(a->command_view, b->command_view);
    if (!order) order = slice_compare(a->substitute, b->substitute);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct platform_words platform_words_clone(const struct platform_words *x) {
    struct platform_words copy = *x;
    copy.words = ast_field_list_clone(copy.words);
    return copy;
}
bool platform_words_equal(const struct platform_words *a, const struct platform_words *b) {
    return slice_equal(a->platform, b->platform) && slice_equal(a->package, b->package) && ast_field_list_equal(a->words, b->words);
}
int platform_words_compare(const struct platform_words *a, const struct platform_words *b) {
    int order = slice_compare(a->platform, b->platform);
    if (!order) order = slice_compare(a->package, b->package);
    return order ? order : ast_field_list_compare(a->words, b->words);
}
struct slice_slice_slice_type_expr_triple_map slice_slice_slice_type_expr_triple_map_clone(struct slice_slice_slice_type_expr_triple_map x) {
    struct slice_slice_slice_type_expr_triple_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_type_expr_triple_clone(&item->value);
    }
    return copy;
}
bool slice_slice_slice_type_expr_triple_map_equal(struct slice_slice_slice_type_expr_triple_map a, struct slice_slice_slice_type_expr_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_slice_type_expr_triple_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_slice_type_expr_triple_map_compare(struct slice_slice_slice_type_expr_triple_map a, struct slice_slice_slice_type_expr_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_slice_type_expr_triple_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_ref_map slice_expr_ref_map_clone(struct slice_expr_ref_map x) {
    struct slice_expr_ref_map copy = COPY(x);
    return copy;
}
bool slice_expr_ref_map_equal(struct slice_expr_ref_map a, struct slice_expr_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && expr_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_expr_ref_map_compare(struct slice_expr_ref_map a, struct slice_expr_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : expr_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_ast_action_map slice_slice_pair_ast_action_map_clone(struct slice_slice_pair_ast_action_map x) {
    struct slice_slice_pair_ast_action_map copy = COPY(x);
    EACH (item, copy) {
        item->value = ast_action_clone(&item->value);
    }
    return copy;
}
bool slice_slice_pair_ast_action_map_equal(struct slice_slice_pair_ast_action_map a, struct slice_slice_pair_ast_action_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && ast_action_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_ast_action_map_compare(struct slice_slice_pair_ast_action_map a, struct slice_slice_pair_ast_action_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = ast_action_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bind_bindings bind_bindings_clone(const struct bind_bindings *x) {
    struct bind_bindings copy = *x;
    copy.pairs = slice_slice_slice_type_expr_triple_map_clone(copy.pairs);
    copy.dialogs = slice_slice_map_clone(copy.dialogs);
    copy.generated = ast_action_list_clone(copy.generated);
    copy.persist = slice_list_clone(copy.persist);
    copy.states = slice_expr_ref_map_clone(copy.states);
    copy.setters = slice_slice_pair_ast_action_map_clone(copy.setters);
    return copy;
}
bool bind_bindings_equal(const struct bind_bindings *a, const struct bind_bindings *b) {
    return slice_slice_slice_type_expr_triple_map_equal(a->pairs, b->pairs) && slice_slice_map_equal(a->dialogs, b->dialogs) && ast_action_list_equal(a->generated, b->generated) && slice_list_equal(a->persist, b->persist) && slice_expr_ref_map_equal(a->states, b->states) && slice_slice_pair_ast_action_map_equal(a->setters, b->setters) && syntax_span_option_equal(a->list_press, b->list_press);
}
int bind_bindings_compare(const struct bind_bindings *a, const struct bind_bindings *b) {
    int order = slice_slice_slice_type_expr_triple_map_compare(a->pairs, b->pairs);
    if (!order) order = slice_slice_map_compare(a->dialogs, b->dialogs);
    if (!order) order = ast_action_list_compare(a->generated, b->generated);
    if (!order) order = slice_list_compare(a->persist, b->persist);
    if (!order) order = slice_expr_ref_map_compare(a->states, b->states);
    if (!order) order = slice_slice_pair_ast_action_map_compare(a->setters, b->setters);
    return order ? order : syntax_span_option_compare(a->list_press, b->list_press);
}
struct slice_expr_option_map slice_expr_option_map_clone(struct slice_expr_option_map x) {
    struct slice_expr_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_option_clone(item->value);
    }
    return copy;
}
bool slice_expr_option_map_equal(struct slice_expr_option_map a, struct slice_expr_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_expr_option_map_compare(struct slice_expr_option_map a, struct slice_expr_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct outcome_ctx outcome_ctx_clone(const struct outcome_ctx *x) {
    struct outcome_ctx copy = *x;
    copy.res_gates = slice_expr_option_map_clone(copy.res_gates);
    copy.res_shape_fields = slice_bool_bool_pair_map_clone(copy.res_shape_fields);
    copy.muts = slice_set_clone(copy.muts);
    copy.shadowed = slice_set_clone(copy.shadowed);
    copy.used_gates = slice_set_clone(copy.used_gates);
    copy.idle_tests = slice_set_clone(copy.idle_tests);
    return copy;
}
bool outcome_ctx_equal(const struct outcome_ctx *a, const struct outcome_ctx *b) {
    return slice_expr_option_map_equal(a->res_gates, b->res_gates) && slice_bool_bool_pair_map_equal(a->res_shape_fields, b->res_shape_fields) && slice_set_equal(a->muts, b->muts) && slice_set_equal(a->shadowed, b->shadowed) && slice_set_equal(a->used_gates, b->used_gates) && slice_set_equal(a->idle_tests, b->idle_tests);
}
int outcome_ctx_compare(const struct outcome_ctx *a, const struct outcome_ctx *b) {
    int order = slice_expr_option_map_compare(a->res_gates, b->res_gates);
    if (!order) order = slice_bool_bool_pair_map_compare(a->res_shape_fields, b->res_shape_fields);
    if (!order) order = slice_set_compare(a->muts, b->muts);
    if (!order) order = slice_set_compare(a->shadowed, b->shadowed);
    if (!order) order = slice_set_compare(a->used_gates, b->used_gates);
    return order ? order : slice_set_compare(a->idle_tests, b->idle_tests);
}
struct size_expr_map size_expr_map_clone(struct size_expr_map x) {
    struct size_expr_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_clone(&item->value);
    }
    return copy;
}
bool size_expr_map_equal(struct size_expr_map a, struct size_expr_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && expr_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_expr_map_compare(struct size_expr_map a, struct size_expr_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = expr_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct choices choices_clone(const struct choices *x) {
    struct choices copy = *x;
    copy.values = expr_list_clone(copy.values);
    copy.chosen = size_expr_map_clone(copy.chosen);
    return copy;
}
bool choices_equal(const struct choices *a, const struct choices *b) {
    return slice_equal(a->property, b->property) && a->number == b->number && expr_list_equal(a->values, b->values) && size_expr_map_equal(a->chosen, b->chosen) && a->computed == b->computed;
}
int choices_compare(const struct choices *a, const struct choices *b) {
    int order = slice_compare(a->property, b->property);
    if (!order) order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = expr_list_compare(a->values, b->values);
    if (!order) order = size_expr_map_compare(a->chosen, b->chosen);
    return order ? order : (a->computed > b->computed) - (a->computed < b->computed);
}
struct slice_choices_map slice_choices_map_clone(struct slice_choices_map x) {
    struct slice_choices_map copy = COPY(x);
    EACH (item, copy) {
        item->value = choices_clone(&item->value);
    }
    return copy;
}
bool slice_choices_map_equal(struct slice_choices_map a, struct slice_choices_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && choices_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_choices_map_compare(struct slice_choices_map a, struct slice_choices_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = choices_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sizing_calls sizing_calls_clone(const struct sizing_calls *x) {
    struct sizing_calls copy = *x;
    copy.rows = slice_choices_map_clone(copy.rows);
    return copy;
}
bool sizing_calls_equal(const struct sizing_calls *a, const struct sizing_calls *b) {
    return a->count == b->count && slice_choices_map_equal(a->rows, b->rows);
}
int sizing_calls_compare(const struct sizing_calls *a, const struct sizing_calls *b) {
    int order = (a->count > b->count) - (a->count < b->count);
    return order ? order : slice_choices_map_compare(a->rows, b->rows);
}
struct outer outer_clone(const struct outer *x) {
    return *x;
}
bool outer_equal(const struct outer *a, const struct outer *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OUTER_ELEMENT:
        return slice_equal(a->element, b->element);
    case OUTER_CALL:
        return slice_equal(a->call, b->call);
    default:
        return true;
    }
}
int outer_compare(const struct outer *a, const struct outer *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case OUTER_ELEMENT: {
        return slice_compare(a->element, b->element);
    }
    case OUTER_CALL: {
        return slice_compare(a->call, b->call);
    }
    default:
        return 0;
    }
}
struct slice_style_decl_map slice_style_decl_map_clone(struct slice_style_decl_map x) {
    struct slice_style_decl_map copy = COPY(x);
    EACH (item, copy) {
        item->value = style_decl_clone(&item->value);
    }
    return copy;
}
bool slice_style_decl_map_equal(struct slice_style_decl_map a, struct slice_style_decl_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && style_decl_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_style_decl_map_compare(struct slice_style_decl_map a, struct slice_style_decl_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = style_decl_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sizing_site sizing_site_clone(const struct sizing_site *x) {
    struct sizing_site copy = *x;
    copy.styles = slice_style_decl_map_clone(copy.styles);
    copy.declared = slice_style_decl_map_clone(copy.declared);
    copy.sizes = slice_style_decl_map_clone(copy.sizes);
    return copy;
}
bool sizing_site_equal(const struct sizing_site *a, const struct sizing_site *b) {
    return slice_style_decl_map_equal(a->styles, b->styles) && slice_style_decl_map_equal(a->declared, b->declared) && slice_style_decl_map_equal(a->sizes, b->sizes) && (a->sized == b->sized || (a->sized && b->sized && slice_sizing_calls_map_equal((*a->sized), (*b->sized))));
}
int sizing_site_compare(const struct sizing_site *a, const struct sizing_site *b) {
    int order = slice_style_decl_map_compare(a->styles, b->styles);
    if (!order) order = slice_style_decl_map_compare(a->declared, b->declared);
    if (!order) order = slice_style_decl_map_compare(a->sizes, b->sizes);
    return order ? order : (!a->sized || !b->sized ? !!a->sized - !!b->sized : slice_sizing_calls_map_compare((*a->sized), (*b->sized)));
}
struct ast_node_list_x7 ast_node_list_x7_clone(const struct ast_node_list_x7 *x) {
    struct ast_node_list_x7 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = ast_node_list_clone(copy.at[i]);
    return copy;
}
bool ast_node_list_x7_equal(const struct ast_node_list_x7 *a, const struct ast_node_list_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(ast_node_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int ast_node_list_x7_compare(const struct ast_node_list_x7 *a, const struct ast_node_list_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = ast_node_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ast_attr_list_expr_option_syntax_span_triple ast_attr_list_expr_option_syntax_span_triple_clone(const struct ast_attr_list_expr_option_syntax_span_triple *x) {
    struct ast_attr_list_expr_option_syntax_span_triple copy = *x;
    copy.first = ast_attr_list_clone(copy.first);
    copy.second = expr_option_clone(copy.second);
    return copy;
}
bool ast_attr_list_expr_option_syntax_span_triple_equal(const struct ast_attr_list_expr_option_syntax_span_triple *a, const struct ast_attr_list_expr_option_syntax_span_triple *b) {
    return ast_attr_list_equal(a->first, b->first) && expr_option_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int ast_attr_list_expr_option_syntax_span_triple_compare(const struct ast_attr_list_expr_option_syntax_span_triple *a, const struct ast_attr_list_expr_option_syntax_span_triple *b) {
    int order = ast_attr_list_compare(a->first, b->first);
    if (!order) order = expr_option_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct ast_attr_list_expr_option_syntax_span_triple_option ast_attr_list_expr_option_syntax_span_triple_option_clone(struct ast_attr_list_expr_option_syntax_span_triple_option x) {
    struct ast_attr_list_expr_option_syntax_span_triple_option copy = x;
    if (copy.some) copy.value = ast_attr_list_expr_option_syntax_span_triple_clone(&copy.value);
    return copy;
}
bool ast_attr_list_expr_option_syntax_span_triple_option_equal(struct ast_attr_list_expr_option_syntax_span_triple_option a, struct ast_attr_list_expr_option_syntax_span_triple_option b) {
    return a.some == b.some && (!a.some || ast_attr_list_expr_option_syntax_span_triple_equal(&a.value, &b.value));
}
int ast_attr_list_expr_option_syntax_span_triple_option_compare(struct ast_attr_list_expr_option_syntax_span_triple_option a, struct ast_attr_list_expr_option_syntax_span_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_list_expr_option_syntax_span_triple_compare(&a.value, &b.value);
}
struct expr_syntax_error_result expr_syntax_error_result_clone(const struct expr_syntax_error_result *x) {
    struct expr_syntax_error_result copy = *x;
    if (copy.ok) copy.value = expr_clone(&copy.value);
    return copy;
}
bool expr_syntax_error_result_equal(const struct expr_syntax_error_result *a, const struct expr_syntax_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? expr_equal(&a->value, &b->value) : syntax_error_equal(&a->error, &b->error);
}
int expr_syntax_error_result_compare(const struct expr_syntax_error_result *a, const struct expr_syntax_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? expr_compare(&a->value, &b->value) : syntax_error_compare(&a->error, &b->error);
}
struct expr_syntax_error_result_option expr_syntax_error_result_option_clone(struct expr_syntax_error_result_option x) {
    struct expr_syntax_error_result_option copy = x;
    if (copy.some) copy.value = expr_syntax_error_result_clone(&copy.value);
    return copy;
}
bool expr_syntax_error_result_option_equal(struct expr_syntax_error_result_option a, struct expr_syntax_error_result_option b) {
    return a.some == b.some && (!a.some || expr_syntax_error_result_equal(&a.value, &b.value));
}
int expr_syntax_error_result_option_compare(struct expr_syntax_error_result_option a, struct expr_syntax_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_syntax_error_result_compare(&a.value, &b.value);
}
struct list_sections list_sections_clone(const struct list_sections *x) {
    struct list_sections copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.bodies = ast_node_list_x7_clone(&copy.bodies);
    copy.grid = ast_attr_list_expr_option_syntax_span_triple_option_clone(copy.grid);
    copy.empty_list = expr_syntax_error_result_option_clone(copy.empty_list);
    return copy;
}
bool list_sections_equal(const struct list_sections *a, const struct list_sections *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && a->virtualized == b->virtualized && ast_node_list_x7_equal(&a->bodies, &b->bodies) && ast_attr_list_expr_option_syntax_span_triple_option_equal(a->grid, b->grid) && syntax_span_option_equal(a->sticky, b->sticky) && expr_syntax_error_result_option_equal(a->empty_list, b->empty_list);
}
int list_sections_compare(const struct list_sections *a, const struct list_sections *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = (a->virtualized > b->virtualized) - (a->virtualized < b->virtualized);
    if (!order) order = ast_node_list_x7_compare(&a->bodies, &b->bodies);
    if (!order) order = ast_attr_list_expr_option_syntax_span_triple_option_compare(a->grid, b->grid);
    if (!order) order = syntax_span_option_compare(a->sticky, b->sticky);
    return order ? order : expr_syntax_error_result_option_compare(a->empty_list, b->empty_list);
}
struct param_attr_list param_attr_list_clone(struct param_attr_list x) {
    struct param_attr_list copy = COPY(x);
    return copy;
}
bool param_attr_list_equal(struct param_attr_list a, struct param_attr_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(param_attr_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int param_attr_list_compare(struct param_attr_list a, struct param_attr_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = param_attr_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_param component_param_clone(const struct component_param *x) {
    struct component_param copy = *x;
    copy.attrs = param_attr_list_clone(copy.attrs);
    return copy;
}
bool component_param_equal(const struct component_param *a, const struct component_param *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->kind, b->kind) && slice_equal(a->default_, b->default_) && syntax_span_equal(a->default_span, b->default_span) && param_attr_list_equal(a->attrs, b->attrs) && syntax_span_equal(a->span, b->span);
}
int component_param_compare(const struct component_param *a, const struct component_param *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_compare(a->default_, b->default_);
    if (!order) order = syntax_span_compare(a->default_span, b->default_span);
    if (!order) order = param_attr_list_compare(a->attrs, b->attrs);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct param_value param_value_clone(const struct param_value *x) {
    return *x;
}
bool param_value_equal(const struct param_value *a, const struct param_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PARAM_VALUE_STR:
        return slice_equal(a->str, b->str);
    case PARAM_VALUE_NUMBER:
        return a->number == b->number;
    default:
        return true;
    }
}
int param_value_compare(const struct param_value *a, const struct param_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PARAM_VALUE_STR: {
        return slice_compare(a->str, b->str);
    }
    case PARAM_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    default:
        return 0;
    }
}
struct param_attr param_attr_clone(const struct param_attr *x) {
    return *x;
}
bool param_attr_equal(const struct param_attr *a, const struct param_attr *b) {
    return slice_equal(a->name, b->name) && param_value_equal(&a->value, &b->value) && syntax_span_equal(a->span, b->span);
}
int param_attr_compare(const struct param_attr *a, const struct param_attr *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = param_value_compare(&a->value, &b->value);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct hidden_list hidden_list_clone(struct hidden_list x) {
    struct hidden_list copy = COPY(x);
    return copy;
}
bool hidden_list_equal(struct hidden_list a, struct hidden_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(hidden_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int hidden_list_compare(struct hidden_list a, struct hidden_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = hidden_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct partial partial_clone(const struct partial *x) {
    struct partial copy = *x;
    copy.file = copy.file ? BOX(ast_file_clone(copy.file)) : nullptr;
    copy.errors = syntax_error_list_clone(copy.errors);
    copy.hidden = hidden_list_clone(copy.hidden);
    return copy;
}
bool partial_equal(const struct partial *a, const struct partial *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && syntax_error_list_equal(a->errors, b->errors) && hidden_list_equal(a->hidden, b->hidden);
}
int partial_compare(const struct partial *a, const struct partial *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = syntax_error_list_compare(a->errors, b->errors);
    return order ? order : hidden_list_compare(a->hidden, b->hidden);
}
struct lexer_token_list lexer_token_list_clone(struct lexer_token_list x) {
    struct lexer_token_list copy = COPY(x);
    return copy;
}
bool lexer_token_list_equal(struct lexer_token_list a, struct lexer_token_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lexer_token_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lexer_token_list_compare(struct lexer_token_list a, struct lexer_token_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lexer_token_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_syntax_span_triple_list syntax_span_syntax_span_syntax_span_triple_list_clone(struct syntax_span_syntax_span_syntax_span_triple_list x) {
    struct syntax_span_syntax_span_syntax_span_triple_list copy = COPY(x);
    return copy;
}
bool syntax_span_syntax_span_syntax_span_triple_list_equal(struct syntax_span_syntax_span_syntax_span_triple_list a, struct syntax_span_syntax_span_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_syntax_span_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_syntax_span_syntax_span_triple_list_compare(struct syntax_span_syntax_span_syntax_span_triple_list a, struct syntax_span_syntax_span_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_syntax_span_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_pair_list syntax_span_syntax_span_pair_list_clone(struct syntax_span_syntax_span_pair_list x) {
    struct syntax_span_syntax_span_pair_list copy = COPY(x);
    return copy;
}
bool syntax_span_syntax_span_pair_list_equal(struct syntax_span_syntax_span_pair_list a, struct syntax_span_syntax_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_syntax_span_pair_list_compare(struct syntax_span_syntax_span_pair_list a, struct syntax_span_syntax_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_error_migrate_edit_list_bool_tuple_list slice_syntax_error_migrate_edit_list_bool_tuple_list_clone(struct slice_syntax_error_migrate_edit_list_bool_tuple_list x) {
    struct slice_syntax_error_migrate_edit_list_bool_tuple_list copy = COPY(x);
    EACH (item, copy) *item = slice_syntax_error_migrate_edit_list_bool_tuple_clone(item);
    return copy;
}
bool slice_syntax_error_migrate_edit_list_bool_tuple_list_equal(struct slice_syntax_error_migrate_edit_list_bool_tuple_list a, struct slice_syntax_error_migrate_edit_list_bool_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_error_migrate_edit_list_bool_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_syntax_error_migrate_edit_list_bool_tuple_list_compare(struct slice_syntax_error_migrate_edit_list_bool_tuple_list a, struct slice_syntax_error_migrate_edit_list_bool_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_error_migrate_edit_list_bool_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct migrate_edit_list migrate_edit_list_clone(struct migrate_edit_list x) {
    struct migrate_edit_list copy = COPY(x);
    return copy;
}
bool migrate_edit_list_equal(struct migrate_edit_list a, struct migrate_edit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(migrate_edit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int migrate_edit_list_compare(struct migrate_edit_list a, struct migrate_edit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = migrate_edit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct migrate_edit_list_option migrate_edit_list_option_clone(struct migrate_edit_list_option x) {
    struct migrate_edit_list_option copy = x;
    if (copy.some) copy.value = migrate_edit_list_clone(copy.value);
    return copy;
}
bool migrate_edit_list_option_equal(struct migrate_edit_list_option a, struct migrate_edit_list_option b) {
    return a.some == b.some && (!a.some || migrate_edit_list_equal(a.value, b.value));
}
int migrate_edit_list_option_compare(struct migrate_edit_list_option a, struct migrate_edit_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return migrate_edit_list_compare(a.value, b.value);
}
struct slice_syntax_span_bool_triple_list slice_syntax_span_bool_triple_list_clone(struct slice_syntax_span_bool_triple_list x) {
    struct slice_syntax_span_bool_triple_list copy = COPY(x);
    return copy;
}
bool slice_syntax_span_bool_triple_list_equal(struct slice_syntax_span_bool_triple_list a, struct slice_syntax_span_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_span_bool_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_syntax_span_bool_triple_list_compare(struct slice_syntax_span_bool_triple_list a, struct slice_syntax_span_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_span_bool_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cst_event_list cst_event_list_clone(struct cst_event_list x) {
    struct cst_event_list copy = COPY(x);
    return copy;
}
bool cst_event_list_equal(struct cst_event_list a, struct cst_event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(cst_event_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int cst_event_list_compare(struct cst_event_list a, struct cst_event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = cst_event_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cst_sink cst_sink_clone(const struct cst_sink *x) {
    struct cst_sink copy = *x;
    copy.events = cst_event_list_clone(copy.events);
    return copy;
}
bool cst_sink_equal(const struct cst_sink *a, const struct cst_sink *b) {
    return cst_event_list_equal(a->events, b->events) && a->seq == b->seq;
}
int cst_sink_compare(const struct cst_sink *a, const struct cst_sink *b) {
    int order = cst_event_list_compare(a->events, b->events);
    return order ? order : (a->seq > b->seq) - (a->seq < b->seq);
}
struct cst_sink_option cst_sink_option_clone(struct cst_sink_option x) {
    struct cst_sink_option copy = x;
    if (copy.some) copy.value = cst_sink_clone(&copy.value);
    return copy;
}
bool cst_sink_option_equal(struct cst_sink_option a, struct cst_sink_option b) {
    return a.some == b.some && (!a.some || cst_sink_equal(&a.value, &b.value));
}
int cst_sink_option_compare(struct cst_sink_option a, struct cst_sink_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return cst_sink_compare(&a.value, &b.value);
}
struct parser parser_clone(const struct parser *x) {
    struct parser copy = *x;
    copy.lines = slice_list_clone(copy.lines);
    copy.tokens = lexer_token_list_clone(copy.tokens);
    copy.names = name_spans_clone(&copy.names);
    copy.margin_ranges = syntax_span_syntax_span_syntax_span_triple_list_clone(copy.margin_ranges);
    copy.expression_ranges = syntax_span_syntax_span_pair_list_clone(copy.expression_ranges);
    copy.free = slice_syntax_error_migrate_edit_list_bool_tuple_list_clone(copy.free);
    copy.retired = syntax_error_list_clone(copy.retired);
    copy.edits = migrate_edit_list_clone(copy.edits);
    copy.canonical_option_edits = migrate_edit_list_option_clone(copy.canonical_option_edits);
    copy.nested_optionals = slice_list_clone(copy.nested_optionals);
    copy.methods = slice_syntax_span_bool_triple_list_clone(copy.methods);
    copy.recovered = syntax_error_list_clone(copy.recovered);
    copy.hidden = hidden_list_clone(copy.hidden);
    copy.cst = cst_sink_option_clone(copy.cst);
    return copy;
}
bool parser_equal(const struct parser *a, const struct parser *b) {
    return slice_equal(a->source, b->source) && slice_list_equal(a->lines, b->lines) && lexer_token_list_equal(a->tokens, b->tokens) && a->pos == b->pos && syntax_span_option_equal(a->last_content_span, b->last_content_span) && name_spans_equal(&a->names, &b->names) && syntax_span_syntax_span_syntax_span_triple_list_equal(a->margin_ranges, b->margin_ranges) && syntax_span_syntax_span_pair_list_equal(a->expression_ranges, b->expression_ranges) && a->depth == b->depth && a->type_depth == b->type_depth && a->stmt_depth == b->stmt_depth && a->view_depth == b->view_depth && a->last == b->last && slice_syntax_error_migrate_edit_list_bool_tuple_list_equal(a->free, b->free) && syntax_error_list_equal(a->retired, b->retired) && migrate_edit_list_equal(a->edits, b->edits) && migrate_edit_list_option_equal(a->canonical_option_edits, b->canonical_option_edits) && slice_list_equal(a->nested_optionals, b->nested_optionals) && slice_syntax_span_bool_triple_list_equal(a->methods, b->methods) && a->in_block == b->in_block && a->recover == b->recover && syntax_error_list_equal(a->recovered, b->recovered) && hidden_list_equal(a->hidden, b->hidden) && a->first_refused == b->first_refused && a->opt_seq == b->opt_seq && cst_sink_option_equal(a->cst, b->cst) && a->stop_before_strict_eq == b->stop_before_strict_eq;
}
int parser_compare(const struct parser *a, const struct parser *b) {
    int order = slice_compare(a->source, b->source);
    if (!order) order = slice_list_compare(a->lines, b->lines);
    if (!order) order = lexer_token_list_compare(a->tokens, b->tokens);
    if (!order) order = (a->pos > b->pos) - (a->pos < b->pos);
    if (!order) order = syntax_span_option_compare(a->last_content_span, b->last_content_span);
    if (!order) order = name_spans_compare(&a->names, &b->names);
    if (!order) order = syntax_span_syntax_span_syntax_span_triple_list_compare(a->margin_ranges, b->margin_ranges);
    if (!order) order = syntax_span_syntax_span_pair_list_compare(a->expression_ranges, b->expression_ranges);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = (a->type_depth > b->type_depth) - (a->type_depth < b->type_depth);
    if (!order) order = (a->stmt_depth > b->stmt_depth) - (a->stmt_depth < b->stmt_depth);
    if (!order) order = (a->view_depth > b->view_depth) - (a->view_depth < b->view_depth);
    if (!order) order = (a->last > b->last) - (a->last < b->last);
    if (!order) order = slice_syntax_error_migrate_edit_list_bool_tuple_list_compare(a->free, b->free);
    if (!order) order = syntax_error_list_compare(a->retired, b->retired);
    if (!order) order = migrate_edit_list_compare(a->edits, b->edits);
    if (!order) order = migrate_edit_list_option_compare(a->canonical_option_edits, b->canonical_option_edits);
    if (!order) order = slice_list_compare(a->nested_optionals, b->nested_optionals);
    if (!order) order = slice_syntax_span_bool_triple_list_compare(a->methods, b->methods);
    if (!order) order = (a->in_block > b->in_block) - (a->in_block < b->in_block);
    if (!order) order = (a->recover > b->recover) - (a->recover < b->recover);
    if (!order) order = syntax_error_list_compare(a->recovered, b->recovered);
    if (!order) order = hidden_list_compare(a->hidden, b->hidden);
    if (!order) order = (a->first_refused > b->first_refused) - (a->first_refused < b->first_refused);
    if (!order) order = (a->opt_seq > b->opt_seq) - (a->opt_seq < b->opt_seq);
    if (!order) order = cst_sink_option_compare(a->cst, b->cst);
    return order ? order : (a->stop_before_strict_eq > b->stop_before_strict_eq) - (a->stop_before_strict_eq < b->stop_before_strict_eq);
}
struct cst_mark cst_mark_clone(struct cst_mark x) {
    return x;
}
bool cst_mark_equal(struct cst_mark a, struct cst_mark b) {
    return a.value == b.value;
}
int cst_mark_compare(struct cst_mark a, struct cst_mark b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct cst_event cst_event_clone(struct cst_event x) {
    return x;
}
bool cst_event_equal(struct cst_event a, struct cst_event b) {
    return a.start_raw == b.start_raw && a.end_raw == b.end_raw && a.kind == b.kind && a.seq == b.seq;
}
int cst_event_compare(struct cst_event a, struct cst_event b) {
    int order = (a.start_raw > b.start_raw) - (a.start_raw < b.start_raw);
    if (!order) order = (a.end_raw > b.end_raw) - (a.end_raw < b.end_raw);
    if (!order) order = (a.kind > b.kind) - (a.kind < b.kind);
    return order ? order : (a.seq > b.seq) - (a.seq < b.seq);
}
struct match_pattern_ast_node_list_syntax_span_triple_list match_pattern_ast_node_list_syntax_span_triple_list_clone(struct match_pattern_ast_node_list_syntax_span_triple_list x) {
    struct match_pattern_ast_node_list_syntax_span_triple_list copy = COPY(x);
    EACH (item, copy) *item = match_pattern_ast_node_list_syntax_span_triple_clone(item);
    return copy;
}
bool match_pattern_ast_node_list_syntax_span_triple_list_equal(struct match_pattern_ast_node_list_syntax_span_triple_list a, struct match_pattern_ast_node_list_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(match_pattern_ast_node_list_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int match_pattern_ast_node_list_syntax_span_triple_list_compare(struct match_pattern_ast_node_list_syntax_span_triple_list a, struct match_pattern_ast_node_list_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = match_pattern_ast_node_list_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cases_ast_node_list cases_ast_node_list_clone(const struct cases_ast_node_list *x) {
    struct cases_ast_node_list copy = *x;
    switch (copy.kind) {
    case CASES_AST_NODE_LIST_OPTION:
        copy.option.some = slice_ast_node_list_pair_clone(&copy.option.some);
        copy.option.none = ast_node_list_clone(copy.option.none);
        break;
    case CASES_AST_NODE_LIST_LISTED:
        copy.listed = match_pattern_ast_node_list_syntax_span_triple_list_clone(copy.listed);
        break;
    default:
        break;
    }
    return copy;
}
bool cases_ast_node_list_equal(const struct cases_ast_node_list *a, const struct cases_ast_node_list *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CASES_AST_NODE_LIST_OPTION:
        return slice_ast_node_list_pair_equal(&a->option.some, &b->option.some) && ast_node_list_equal(a->option.none, b->option.none);
    case CASES_AST_NODE_LIST_LISTED:
        return match_pattern_ast_node_list_syntax_span_triple_list_equal(a->listed, b->listed);
    default:
        return true;
    }
}
int cases_ast_node_list_compare(const struct cases_ast_node_list *a, const struct cases_ast_node_list *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CASES_AST_NODE_LIST_OPTION: {
        int order = slice_ast_node_list_pair_compare(&a->option.some, &b->option.some);
        return order ? order : ast_node_list_compare(a->option.none, b->option.none);
    }
    case CASES_AST_NODE_LIST_LISTED: {
        return match_pattern_ast_node_list_syntax_span_triple_list_compare(a->listed, b->listed);
    }
    default:
        return 0;
    }
}
struct match_pattern_stmt_list_syntax_span_triple_list match_pattern_stmt_list_syntax_span_triple_list_clone(struct match_pattern_stmt_list_syntax_span_triple_list x) {
    struct match_pattern_stmt_list_syntax_span_triple_list copy = COPY(x);
    EACH (item, copy) *item = match_pattern_stmt_list_syntax_span_triple_clone(item);
    return copy;
}
bool match_pattern_stmt_list_syntax_span_triple_list_equal(struct match_pattern_stmt_list_syntax_span_triple_list a, struct match_pattern_stmt_list_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(match_pattern_stmt_list_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int match_pattern_stmt_list_syntax_span_triple_list_compare(struct match_pattern_stmt_list_syntax_span_triple_list a, struct match_pattern_stmt_list_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = match_pattern_stmt_list_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cases_stmt_list cases_stmt_list_clone(const struct cases_stmt_list *x) {
    struct cases_stmt_list copy = *x;
    switch (copy.kind) {
    case CASES_STMT_LIST_OPTION:
        copy.option.some = slice_stmt_list_pair_clone(&copy.option.some);
        copy.option.none = stmt_list_clone(copy.option.none);
        break;
    case CASES_STMT_LIST_LISTED:
        copy.listed = match_pattern_stmt_list_syntax_span_triple_list_clone(copy.listed);
        break;
    default:
        break;
    }
    return copy;
}
bool cases_stmt_list_equal(const struct cases_stmt_list *a, const struct cases_stmt_list *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CASES_STMT_LIST_OPTION:
        return slice_stmt_list_pair_equal(&a->option.some, &b->option.some) && stmt_list_equal(a->option.none, b->option.none);
    case CASES_STMT_LIST_LISTED:
        return match_pattern_stmt_list_syntax_span_triple_list_equal(a->listed, b->listed);
    default:
        return true;
    }
}
int cases_stmt_list_compare(const struct cases_stmt_list *a, const struct cases_stmt_list *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CASES_STMT_LIST_OPTION: {
        int order = slice_stmt_list_pair_compare(&a->option.some, &b->option.some);
        return order ? order : stmt_list_compare(a->option.none, b->option.none);
    }
    case CASES_STMT_LIST_LISTED: {
        return match_pattern_stmt_list_syntax_span_triple_list_compare(a->listed, b->listed);
    }
    default:
        return 0;
    }
}
struct slice_expr_pair slice_expr_pair_clone(const struct slice_expr_pair *x) {
    struct slice_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool slice_expr_pair_equal(const struct slice_expr_pair *a, const struct slice_expr_pair *b) {
    return slice_equal(a->first, b->first) && expr_equal(&a->second, &b->second);
}
int slice_expr_pair_compare(const struct slice_expr_pair *a, const struct slice_expr_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct match_pattern_expr_syntax_span_triple_list match_pattern_expr_syntax_span_triple_list_clone(struct match_pattern_expr_syntax_span_triple_list x) {
    struct match_pattern_expr_syntax_span_triple_list copy = COPY(x);
    EACH (item, copy) *item = match_pattern_expr_syntax_span_triple_clone(item);
    return copy;
}
bool match_pattern_expr_syntax_span_triple_list_equal(struct match_pattern_expr_syntax_span_triple_list a, struct match_pattern_expr_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(match_pattern_expr_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int match_pattern_expr_syntax_span_triple_list_compare(struct match_pattern_expr_syntax_span_triple_list a, struct match_pattern_expr_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = match_pattern_expr_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cases_expr cases_expr_clone(const struct cases_expr *x) {
    struct cases_expr copy = *x;
    switch (copy.kind) {
    case CASES_EXPR_OPTION:
        copy.option.some = slice_expr_pair_clone(&copy.option.some);
        copy.option.none = expr_clone(&copy.option.none);
        break;
    case CASES_EXPR_LISTED:
        copy.listed = match_pattern_expr_syntax_span_triple_list_clone(copy.listed);
        break;
    default:
        break;
    }
    return copy;
}
bool cases_expr_equal(const struct cases_expr *a, const struct cases_expr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CASES_EXPR_OPTION:
        return slice_expr_pair_equal(&a->option.some, &b->option.some) && expr_equal(&a->option.none, &b->option.none);
    case CASES_EXPR_LISTED:
        return match_pattern_expr_syntax_span_triple_list_equal(a->listed, b->listed);
    default:
        return true;
    }
}
int cases_expr_compare(const struct cases_expr *a, const struct cases_expr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CASES_EXPR_OPTION: {
        int order = slice_expr_pair_compare(&a->option.some, &b->option.some);
        return order ? order : expr_compare(&a->option.none, &b->option.none);
    }
    case CASES_EXPR_LISTED: {
        return match_pattern_expr_syntax_span_triple_list_compare(a->listed, b->listed);
    }
    default:
        return 0;
    }
}
struct element_head element_head_clone(const struct element_head *x) {
    struct element_head copy = *x;
    copy.positional = expr_list_clone(copy.positional);
    copy.attrs = ast_attr_list_clone(copy.attrs);
    return copy;
}
bool element_head_equal(const struct element_head *a, const struct element_head *b) {
    return expr_list_equal(a->positional, b->positional) && ast_attr_list_equal(a->attrs, b->attrs) && a->paren_touching == b->paren_touching && a->indented == b->indented;
}
int element_head_compare(const struct element_head *a, const struct element_head *b) {
    int order = expr_list_compare(a->positional, b->positional);
    if (!order) order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = (a->paren_touching > b->paren_touching) - (a->paren_touching < b->paren_touching);
    return order ? order : (a->indented > b->indented) - (a->indented < b->indented);
}
struct fact fact_clone(struct fact x) {
    return x;
}
bool fact_equal(struct fact a, struct fact b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FACT_IS:
        return a.is == b.is;
    default:
        return true;
    }
}
int fact_compare(struct fact a, struct fact b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FACT_IS: {
        return (a.is > b.is) - (a.is < b.is);
    }
    default:
        return 0;
    }
}
struct platform platform_clone(const struct platform *x) {
    struct platform copy = *x;
    copy.known = slice_list_clone(copy.known);
    return copy;
}
bool platform_equal(const struct platform *a, const struct platform *b) {
    return slice_equal(a->name, b->name) && slice_list_equal(a->known, b->known);
}
int platform_compare(const struct platform *a, const struct platform *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : slice_list_compare(a->known, b->known);
}
struct routes_line_list routes_line_list_clone(struct routes_line_list x) {
    struct routes_line_list copy = COPY(x);
    EACH (item, copy) *item = routes_line_clone(item);
    return copy;
}
bool routes_line_list_equal(struct routes_line_list a, struct routes_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(routes_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int routes_line_list_compare(struct routes_line_list a, struct routes_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = routes_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct routes_line routes_line_clone(const struct routes_line *x) {
    struct routes_line copy = *x;
    switch (copy.kind) {
    case ROUTES_LINE_FRAGMENT:
        copy.fragment.lines = routes_line_list_clone(copy.fragment.lines);
        break;
    case ROUTES_LINE_ROUTE:
        copy.route.row = copy.route.row ? BOX(route_decl_clone(copy.route.row)) : nullptr;
        copy.route.lines = routes_line_list_clone(copy.route.lines);
        break;
    case ROUTES_LINE_REDIRECT:
        copy.redirect = route_redirect_decl_clone(&copy.redirect);
        break;
    default:
        break;
    }
    return copy;
}
bool routes_line_equal(const struct routes_line *a, const struct routes_line *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROUTES_LINE_FRAGMENT:
        return slice_equal(a->fragment.name, b->fragment.name) && syntax_span_equal(a->fragment.span, b->fragment.span) && routes_line_list_equal(a->fragment.lines, b->fragment.lines);
    case ROUTES_LINE_CALL:
        return slice_equal(a->call.name, b->call.name) && syntax_span_equal(a->call.span, b->call.span);
    case ROUTES_LINE_ROUTE:
        return (a->route.row == b->route.row || (a->route.row && b->route.row && route_decl_equal(a->route.row, b->route.row))) && routes_line_list_equal(a->route.lines, b->route.lines);
    case ROUTES_LINE_REDIRECT:
        return route_redirect_decl_equal(&a->redirect, &b->redirect);
    default:
        return true;
    }
}
int routes_line_compare(const struct routes_line *a, const struct routes_line *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROUTES_LINE_FRAGMENT: {
        int order = slice_compare(a->fragment.name, b->fragment.name);
        if (!order) order = syntax_span_compare(a->fragment.span, b->fragment.span);
        return order ? order : routes_line_list_compare(a->fragment.lines, b->fragment.lines);
    }
    case ROUTES_LINE_CALL: {
        int order = slice_compare(a->call.name, b->call.name);
        return order ? order : syntax_span_compare(a->call.span, b->call.span);
    }
    case ROUTES_LINE_ROUTE: {
        int order = (!a->route.row || !b->route.row ? !!a->route.row - !!b->route.row : route_decl_compare(a->route.row, b->route.row));
        return order ? order : routes_line_list_compare(a->route.lines, b->route.lines);
    }
    case ROUTES_LINE_REDIRECT: {
        return route_redirect_decl_compare(&a->redirect, &b->redirect);
    }
    default:
        return 0;
    }
}
struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map slice_syntax_span_routes_line_list_syntax_span_list_triple_map_clone(struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map x) {
    struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_routes_line_list_syntax_span_list_triple_clone(&item->value);
    }
    return copy;
}
bool slice_syntax_span_routes_line_list_syntax_span_list_triple_map_equal(struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map a, struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_routes_line_list_syntax_span_list_triple_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_routes_line_list_syntax_span_list_triple_map_compare(struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map a, struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_routes_line_list_syntax_span_list_triple_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct routes_expansion routes_expansion_clone(const struct routes_expansion *x) {
    struct routes_expansion copy = *x;
    copy.fragments = slice_syntax_span_routes_line_list_syntax_span_list_triple_map_clone(copy.fragments);
    copy.unused_rows = route_decl_list_clone(copy.unused_rows);
    copy.active = slice_list_clone(copy.active);
    copy.checked = slice_set_clone(copy.checked);
    copy.rows = route_decl_list_clone(copy.rows);
    copy.redirects = route_redirect_decl_list_clone(copy.redirects);
    return copy;
}
bool routes_expansion_equal(const struct routes_expansion *a, const struct routes_expansion *b) {
    return slice_syntax_span_routes_line_list_syntax_span_list_triple_map_equal(a->fragments, b->fragments) && route_decl_list_equal(a->unused_rows, b->unused_rows) && slice_list_equal(a->active, b->active) && slice_set_equal(a->checked, b->checked) && route_decl_list_equal(a->rows, b->rows) && route_redirect_decl_list_equal(a->redirects, b->redirects);
}
int routes_expansion_compare(const struct routes_expansion *a, const struct routes_expansion *b) {
    int order = slice_syntax_span_routes_line_list_syntax_span_list_triple_map_compare(a->fragments, b->fragments);
    if (!order) order = route_decl_list_compare(a->unused_rows, b->unused_rows);
    if (!order) order = slice_list_compare(a->active, b->active);
    if (!order) order = slice_set_compare(a->checked, b->checked);
    if (!order) order = route_decl_list_compare(a->rows, b->rows);
    return order ? order : route_redirect_decl_list_compare(a->redirects, b->redirects);
}
struct elsewhere elsewhere_clone(const struct elsewhere *x) {
    struct elsewhere copy = *x;
    copy.declaring = size_list_clone(copy.declaring);
    return copy;
}
bool elsewhere_equal(const struct elsewhere *a, const struct elsewhere *b) {
    return slice_equal(a->file, b->file) && a->unit == b->unit && slice_equal(a->declared, b->declared) && size_list_equal(a->declaring, b->declaring);
}
int elsewhere_compare(const struct elsewhere *a, const struct elsewhere *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = (a->unit > b->unit) - (a->unit < b->unit);
    if (!order) order = slice_compare(a->declared, b->declared);
    return order ? order : size_list_compare(a->declaring, b->declaring);
}
struct scope_missing scope_missing_clone(const struct scope_missing *x) {
    return *x;
}
bool scope_missing_equal(const struct scope_missing *a, const struct scope_missing *b) {
    return a->kind == b->kind && slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span);
}
int scope_missing_compare(const struct scope_missing *a, const struct scope_missing *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->name, b->name);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct scope_kind_slice_pair_slice_map scope_kind_slice_pair_slice_map_clone(struct scope_kind_slice_pair_slice_map x) {
    struct scope_kind_slice_pair_slice_map copy = COPY(x);
    return copy;
}
bool scope_kind_slice_pair_slice_map_equal(struct scope_kind_slice_pair_slice_map a, struct scope_kind_slice_pair_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_kind_slice_pair_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int scope_kind_slice_pair_slice_map_compare(struct scope_kind_slice_pair_slice_map a, struct scope_kind_slice_pair_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_kind_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_missing_list scope_missing_list_clone(struct scope_missing_list x) {
    struct scope_missing_list copy = COPY(x);
    return copy;
}
bool scope_missing_list_equal(struct scope_missing_list a, struct scope_missing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_missing_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scope_missing_list_compare(struct scope_missing_list a, struct scope_missing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_missing_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_scope_scope syntax_scope_scope_clone(const struct syntax_scope_scope *x) {
    struct syntax_scope_scope copy = *x;
    copy.names = scope_kind_slice_pair_slice_map_clone(copy.names);
    copy.elsewhere = SHARE(copy.elsewhere);
    copy.missing = scope_missing_list_clone(copy.missing);
    copy.refused = syntax_error_list_clone(copy.refused);
    copy.builtin_types = SHARE(copy.builtin_types);
    copy.shapes = SHARE(copy.shapes);
    copy.foreign_shapes = SHARE(copy.foreign_shapes);
    copy.modules = SHARE(copy.modules);
    copy.data_bindings = SHARE(copy.data_bindings);
    copy.sized = SHARE(copy.sized);
    return copy;
}
bool syntax_scope_scope_equal(const struct syntax_scope_scope *a, const struct syntax_scope_scope *b) {
    return scope_kind_slice_pair_slice_map_equal(a->names, b->names) && a->unit == b->unit && (a->elsewhere == b->elsewhere || (a->elsewhere && b->elsewhere && scope_kind_slice_pair_elsewhere_map_equal((*a->elsewhere), (*b->elsewhere)))) && scope_missing_list_equal(a->missing, b->missing) && syntax_error_list_equal(a->refused, b->refused) && a->roster == b->roster && (a->builtin_types == b->builtin_types || (a->builtin_types && b->builtin_types && slice_set_equal((*a->builtin_types), (*b->builtin_types)))) && (a->shapes == b->shapes || (a->shapes && b->shapes && slice_set_equal((*a->shapes), (*b->shapes)))) && (a->foreign_shapes == b->foreign_shapes || (a->foreign_shapes && b->foreign_shapes && slice_size_slice_pair_list_map_equal((*a->foreign_shapes), (*b->foreign_shapes)))) && (a->modules == b->modules || (a->modules && b->modules && slice_set_equal((*a->modules), (*b->modules)))) && (a->data_bindings == b->data_bindings || (a->data_bindings && b->data_bindings && slice_set_equal((*a->data_bindings), (*b->data_bindings)))) && (a->sized == b->sized || (a->sized && b->sized && slice_set_equal((*a->sized), (*b->sized))));
}
int syntax_scope_scope_compare(const struct syntax_scope_scope *a, const struct syntax_scope_scope *b) {
    int order = scope_kind_slice_pair_slice_map_compare(a->names, b->names);
    if (!order) order = (a->unit > b->unit) - (a->unit < b->unit);
    if (!order) order = (!a->elsewhere || !b->elsewhere ? !!a->elsewhere - !!b->elsewhere : scope_kind_slice_pair_elsewhere_map_compare((*a->elsewhere), (*b->elsewhere)));
    if (!order) order = scope_missing_list_compare(a->missing, b->missing);
    if (!order) order = syntax_error_list_compare(a->refused, b->refused);
    if (!order) order = 0;
    if (!order) order = (!a->builtin_types || !b->builtin_types ? !!a->builtin_types - !!b->builtin_types : slice_set_compare((*a->builtin_types), (*b->builtin_types)));
    if (!order) order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : slice_set_compare((*a->shapes), (*b->shapes)));
    if (!order) order = (!a->foreign_shapes || !b->foreign_shapes ? !!a->foreign_shapes - !!b->foreign_shapes : slice_size_slice_pair_list_map_compare((*a->foreign_shapes), (*b->foreign_shapes)));
    if (!order) order = (!a->modules || !b->modules ? !!a->modules - !!b->modules : slice_set_compare((*a->modules), (*b->modules)));
    if (!order) order = (!a->data_bindings || !b->data_bindings ? !!a->data_bindings - !!b->data_bindings : slice_set_compare((*a->data_bindings), (*b->data_bindings)));
    return order ? order : (!a->sized || !b->sized ? !!a->sized - !!b->sized : slice_set_compare((*a->sized), (*b->sized)));
}
struct syntax_scope_scope syntax_scope_scope_default(void) {
    return (struct syntax_scope_scope){.elsewhere = BOX((struct scope_kind_slice_pair_elsewhere_map){}), .builtin_types = BOX((struct slice_set){}), .shapes = BOX((struct slice_set){}), .foreign_shapes = BOX((struct slice_size_slice_pair_list_map){}), .modules = BOX((struct slice_set){}), .data_bindings = BOX((struct slice_set){}), .sized = BOX((struct slice_set){})};
}
struct scope_seen scope_seen_clone(const struct scope_seen *x) {
    struct scope_seen copy = *x;
    copy.bound = slice_set_clone(copy.bound);
    copy.called = slice_set_clone(copy.called);
    copy.typed = slice_set_clone(copy.typed);
    copy.sources = slice_syntax_span_map_clone(copy.sources);
    return copy;
}
bool scope_seen_equal(const struct scope_seen *a, const struct scope_seen *b) {
    return slice_set_equal(a->bound, b->bound) && slice_set_equal(a->called, b->called) && slice_set_equal(a->typed, b->typed) && slice_syntax_span_map_equal(a->sources, b->sources);
}
int scope_seen_compare(const struct scope_seen *a, const struct scope_seen *b) {
    int order = slice_set_compare(a->bound, b->bound);
    if (!order) order = slice_set_compare(a->called, b->called);
    if (!order) order = slice_set_compare(a->typed, b->typed);
    return order ? order : slice_syntax_span_map_compare(a->sources, b->sources);
}
struct slice_syntax_span_bool_pair_map slice_syntax_span_bool_pair_map_clone(struct slice_syntax_span_bool_pair_map x) {
    struct slice_syntax_span_bool_pair_map copy = COPY(x);
    return copy;
}
bool slice_syntax_span_bool_pair_map_equal(struct slice_syntax_span_bool_pair_map a, struct slice_syntax_span_bool_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_bool_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_bool_pair_map_compare(struct slice_syntax_span_bool_pair_map a, struct slice_syntax_span_bool_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_bool_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct local_ids_targets local_ids_targets_clone(const struct local_ids_targets *x) {
    struct local_ids_targets copy = *x;
    copy.ids = slice_syntax_span_bool_pair_map_clone(copy.ids);
    copy.slots = slice_slice_u8_map_map_clone(copy.slots);
    return copy;
}
bool local_ids_targets_equal(const struct local_ids_targets *a, const struct local_ids_targets *b) {
    return slice_syntax_span_bool_pair_map_equal(a->ids, b->ids) && slice_slice_u8_map_map_equal(a->slots, b->slots) && a->copies == b->copies && a->own_lang_of == b->own_lang_of;
}
int local_ids_targets_compare(const struct local_ids_targets *a, const struct local_ids_targets *b) {
    int order = slice_syntax_span_bool_pair_map_compare(a->ids, b->ids);
    if (!order) order = slice_slice_u8_map_map_compare(a->slots, b->slots);
    if (!order) order = (a->copies > b->copies) - (a->copies < b->copies);
    return order ? order : (a->own_lang_of > b->own_lang_of) - (a->own_lang_of < b->own_lang_of);
}
struct local_ids_targets_option local_ids_targets_option_clone(struct local_ids_targets_option x) {
    struct local_ids_targets_option copy = x;
    if (copy.some) copy.value = local_ids_targets_clone(&copy.value);
    return copy;
}
bool local_ids_targets_option_equal(struct local_ids_targets_option a, struct local_ids_targets_option b) {
    return a.some == b.some && (!a.some || local_ids_targets_equal(&a.value, &b.value));
}
int local_ids_targets_option_compare(struct local_ids_targets_option a, struct local_ids_targets_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return local_ids_targets_compare(&a.value, &b.value);
}
struct rewriter rewriter_clone(const struct rewriter *x) {
    struct rewriter copy = *x;
    copy.locals = slice_list_clone(copy.locals);
    copy.bound = slice_size_map_clone(copy.bound);
    copy.callable = bool_list_clone(copy.callable);
    copy.data = slice_set_option_clone(copy.data);
    copy.targets = local_ids_targets_option_clone(copy.targets);
    return copy;
}
bool rewriter_equal(const struct rewriter *a, const struct rewriter *b) {
    return (a->scope == b->scope || (a->scope && b->scope && syntax_scope_scope_equal(a->scope, b->scope))) && slice_list_equal(a->locals, b->locals) && slice_size_map_equal(a->bound, b->bound) && bool_list_equal(a->callable, b->callable) && (a->seen == b->seen || (a->seen && b->seen && scope_seen_equal(a->seen, b->seen))) && slice_set_option_equal(a->data, b->data) && (a->defaults == b->defaults || (a->defaults && b->defaults && defaults_equal(a->defaults, b->defaults))) && a->command == b->command && local_ids_targets_option_equal(a->targets, b->targets) && (a->dials == b->dials || (a->dials && b->dials && dials_words_equal(a->dials, b->dials)));
}
int rewriter_compare(const struct rewriter *a, const struct rewriter *b) {
    int order = (!a->scope || !b->scope ? !!a->scope - !!b->scope : syntax_scope_scope_compare(a->scope, b->scope));
    if (!order) order = slice_list_compare(a->locals, b->locals);
    if (!order) order = slice_size_map_compare(a->bound, b->bound);
    if (!order) order = bool_list_compare(a->callable, b->callable);
    if (!order) order = (!a->seen || !b->seen ? !!a->seen - !!b->seen : scope_seen_compare(a->seen, b->seen));
    if (!order) order = slice_set_option_compare(a->data, b->data);
    if (!order) order = (!a->defaults || !b->defaults ? !!a->defaults - !!b->defaults : defaults_compare(a->defaults, b->defaults));
    if (!order) order = 0;
    if (!order) order = local_ids_targets_option_compare(a->targets, b->targets);
    return order ? order : (!a->dials || !b->dials ? !!a->dials - !!b->dials : dials_words_compare(a->dials, b->dials));
}
struct slice_slice_field_default_pair_list_map slice_slice_field_default_pair_list_map_clone(struct slice_slice_field_default_pair_list_map x) {
    struct slice_slice_field_default_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_field_default_pair_list_clone(item->value);
    }
    return copy;
}
bool slice_slice_field_default_pair_list_map_equal(struct slice_slice_field_default_pair_list_map a, struct slice_slice_field_default_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_field_default_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_field_default_pair_list_map_compare(struct slice_slice_field_default_pair_list_map a, struct slice_slice_field_default_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_field_default_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_map syntax_span_slice_map_clone(struct syntax_span_slice_map x) {
    struct syntax_span_slice_map copy = COPY(x);
    return copy;
}
bool syntax_span_slice_map_equal(struct syntax_span_slice_map a, struct syntax_span_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_map_compare(struct syntax_span_slice_map a, struct syntax_span_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct defaults defaults_clone(const struct defaults *x) {
    struct defaults copy = *x;
    copy.fields = slice_slice_field_default_pair_list_map_clone(copy.fields);
    copy.functions = slice_set_clone(copy.functions);
    copy.generated_keys = syntax_span_slice_map_clone(copy.generated_keys);
    return copy;
}
bool defaults_equal(const struct defaults *a, const struct defaults *b) {
    return slice_slice_field_default_pair_list_map_equal(a->fields, b->fields) && slice_set_equal(a->functions, b->functions) && syntax_span_slice_map_equal(a->generated_keys, b->generated_keys);
}
int defaults_compare(const struct defaults *a, const struct defaults *b) {
    int order = slice_slice_field_default_pair_list_map_compare(a->fields, b->fields);
    if (!order) order = slice_set_compare(a->functions, b->functions);
    return order ? order : syntax_span_slice_map_compare(a->generated_keys, b->generated_keys);
}
struct dials_runtime_dial dials_runtime_dial_clone(const struct dials_runtime_dial *x) {
    return *x;
}
bool dials_runtime_dial_equal(const struct dials_runtime_dial *a, const struct dials_runtime_dial *b) {
    return slice_equal(a->name, b->name) && a->initial == b->initial && a->low == b->low && a->high == b->high && a->step == b->step && a->persist == b->persist && syntax_span_equal(a->span, b->span);
}
int dials_runtime_dial_compare(const struct dials_runtime_dial *a, const struct dials_runtime_dial *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->initial > b->initial) - (a->initial < b->initial);
    if (!order) order = (a->low > b->low) - (a->low < b->low);
    if (!order) order = (a->high > b->high) - (a->high < b->high);
    if (!order) order = (a->step > b->step) - (a->step < b->step);
    if (!order) order = (a->persist > b->persist) - (a->persist < b->persist);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct dials_runtime_dial_list dials_runtime_dial_list_clone(struct dials_runtime_dial_list x) {
    struct dials_runtime_dial_list copy = COPY(x);
    return copy;
}
bool dials_runtime_dial_list_equal(struct dials_runtime_dial_list a, struct dials_runtime_dial_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dials_runtime_dial_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dials_runtime_dial_list_compare(struct dials_runtime_dial_list a, struct dials_runtime_dial_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dials_runtime_dial_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials dials_clone(const struct dials *x) {
    struct dials copy = *x;
    copy.runtime = dials_runtime_dial_list_clone(copy.runtime);
    copy.fixed = slice_list_clone(copy.fixed);
    copy.own = slice_option_list_clone(copy.own);
    return copy;
}
bool dials_equal(const struct dials *a, const struct dials *b) {
    return dials_runtime_dial_list_equal(a->runtime, b->runtime) && slice_list_equal(a->fixed, b->fixed) && a->unreadable == b->unreadable && slice_option_list_equal(a->own, b->own) && a->declared == b->declared && a->set_declared == b->set_declared;
}
int dials_compare(const struct dials *a, const struct dials *b) {
    int order = dials_runtime_dial_list_compare(a->runtime, b->runtime);
    if (!order) order = slice_list_compare(a->fixed, b->fixed);
    if (!order) order = (a->unreadable > b->unreadable) - (a->unreadable < b->unreadable);
    if (!order) order = slice_option_list_compare(a->own, b->own);
    if (!order) order = (a->declared > b->declared) - (a->declared < b->declared);
    return order ? order : (a->set_declared > b->set_declared) - (a->set_declared < b->set_declared);
}
struct dials_uses dials_uses_clone(const struct dials_uses *x) {
    struct dials_uses copy = *x;
    copy.read = size_set_clone(copy.read);
    copy.write = size_set_clone(copy.write);
    return copy;
}
bool dials_uses_equal(const struct dials_uses *a, const struct dials_uses *b) {
    return size_set_equal(a->read, b->read) && size_set_equal(a->write, b->write);
}
int dials_uses_compare(const struct dials_uses *a, const struct dials_uses *b) {
    int order = size_set_compare(a->read, b->read);
    return order ? order : size_set_compare(a->write, b->write);
}
struct slice_dials_uses_map slice_dials_uses_map_clone(struct slice_dials_uses_map x) {
    struct slice_dials_uses_map copy = COPY(x);
    EACH (item, copy) {
        item->value = dials_uses_clone(&item->value);
    }
    return copy;
}
bool slice_dials_uses_map_equal(struct slice_dials_uses_map a, struct slice_dials_uses_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && dials_uses_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_dials_uses_map_compare(struct slice_dials_uses_map a, struct slice_dials_uses_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = dials_uses_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dials_words dials_words_clone(const struct dials_words *x) {
    struct dials_words copy = *x;
    copy.dials = dials_clone(&copy.dials);
    copy.uses = slice_dials_uses_map_clone(copy.uses);
    copy.functions = slice_size_set_map_clone(copy.functions);
    copy.parameters = slice_size_map_clone(copy.parameters);
    copy.refused = syntax_error_list_clone(copy.refused);
    return copy;
}
bool dials_words_equal(const struct dials_words *a, const struct dials_words *b) {
    return dials_equal(&a->dials, &b->dials) && a->place == b->place && slice_equal(a->component, b->component) && slice_dials_uses_map_equal(a->uses, b->uses) && slice_size_set_map_equal(a->functions, b->functions) && slice_size_map_equal(a->parameters, b->parameters) && a->initial == b->initial && syntax_error_list_equal(a->refused, b->refused);
}
int dials_words_compare(const struct dials_words *a, const struct dials_words *b) {
    int order = dials_compare(&a->dials, &b->dials);
    if (!order) order = (a->place > b->place) - (a->place < b->place);
    if (!order) order = slice_compare(a->component, b->component);
    if (!order) order = slice_dials_uses_map_compare(a->uses, b->uses);
    if (!order) order = slice_size_set_map_compare(a->functions, b->functions);
    if (!order) order = slice_size_map_compare(a->parameters, b->parameters);
    if (!order) order = (a->initial > b->initial) - (a->initial < b->initial);
    return order ? order : syntax_error_list_compare(a->refused, b->refused);
}
struct motion_part motion_part_clone(const struct motion_part *x) {
    return *x;
}
bool motion_part_equal(const struct motion_part *a, const struct motion_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MOTION_PART_TEXT:
        return (a->text == b->text || (a->text && b->text && slice_equal((*a->text), (*b->text))));
    default:
        return true;
    }
}
int motion_part_compare(const struct motion_part *a, const struct motion_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MOTION_PART_TEXT: {
        return (!a->text || !b->text ? !!a->text - !!b->text : slice_compare((*a->text), (*b->text)));
    }
    default:
        return 0;
    }
}
struct file_ref_summary file_ref_summary_clone(const struct file_ref_summary *x) {
    struct file_ref_summary copy = *x;
    copy.bound = slice_set_clone(copy.bound);
    copy.members_bound = slice_set_clone(copy.members_bound);
    copy.called = slice_set_clone(copy.called);
    copy.sources = slice_set_clone(copy.sources);
    return copy;
}
bool file_ref_summary_equal(const struct file_ref_summary *a, const struct file_ref_summary *b) {
    return slice_set_equal(a->bound, b->bound) && slice_set_equal(a->members_bound, b->members_bound) && slice_set_equal(a->called, b->called) && slice_set_equal(a->sources, b->sources);
}
int file_ref_summary_compare(const struct file_ref_summary *a, const struct file_ref_summary *b) {
    int order = slice_set_compare(a->bound, b->bound);
    if (!order) order = slice_set_compare(a->members_bound, b->members_bound);
    if (!order) order = slice_set_compare(a->called, b->called);
    return order ? order : slice_set_compare(a->sources, b->sources);
}
struct sequence sequence_clone(const struct sequence *x) {
    struct sequence copy = *x;
    copy.gate = expr_option_clone(copy.gate);
    copy.key = expr_option_clone(copy.key);
    copy.tracks = expr_clone(&copy.tracks);
    copy.options = slice_expr_syntax_span_triple_list_clone(copy.options);
    return copy;
}
bool sequence_equal(const struct sequence *a, const struct sequence *b) {
    return slice_equal(a->name, b->name) && expr_option_equal(a->gate, b->gate) && expr_option_equal(a->key, b->key) && expr_equal(&a->tracks, &b->tracks) && slice_expr_syntax_span_triple_list_equal(a->options, b->options) && slice_syntax_span_pair_option_equal(a->ended, b->ended) && syntax_span_equal(a->span, b->span);
}
int sequence_compare(const struct sequence *a, const struct sequence *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = expr_option_compare(a->gate, b->gate);
    if (!order) order = expr_option_compare(a->key, b->key);
    if (!order) order = expr_compare(&a->tracks, &b->tracks);
    if (!order) order = slice_expr_syntax_span_triple_list_compare(a->options, b->options);
    if (!order) order = slice_syntax_span_pair_option_compare(a->ended, b->ended);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct tap_form tap_form_clone(const struct tap_form *x) {
    struct tap_form copy = *x;
    switch (copy.kind) {
    case TAP_FORM_DRAG_ENTER:
        copy.drag_enter = copy.drag_enter ? BOX(drag_offer_clone(copy.drag_enter)) : nullptr;
        break;
    case TAP_FORM_DROP:
        copy.drop.offer = copy.drop.offer ? BOX(drag_offer_clone(copy.drop.offer)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool tap_form_equal(const struct tap_form *a, const struct tap_form *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TAP_FORM_PRESS_AT:
        return a->press_at.x == b->press_at.x && a->press_at.y == b->press_at.y;
    case TAP_FORM_DRAG_ENTER:
        return (a->drag_enter == b->drag_enter || (a->drag_enter && b->drag_enter && drag_offer_equal(a->drag_enter, b->drag_enter)));
    case TAP_FORM_DROP:
        return (a->drop.offer == b->drop.offer || (a->drop.offer && b->drop.offer && drag_offer_equal(a->drop.offer, b->drop.offer))) && a->drop.refused == b->drop.refused;
    case TAP_FORM_INTO:
        return slice_equal(a->into, b->into);
    case TAP_FORM_HISTORY:
        return a->history == b->history;
    case TAP_FORM_PINCH:
        return a->pinch.scale == b->pinch.scale && f64_f64_pair_option_equal(a->pinch.at, b->pinch.at);
    case TAP_FORM_WHEEL:
        return a->wheel.dx == b->wheel.dx && a->wheel.dy == b->wheel.dy;
    case TAP_FORM_MEDIA_SESSION:
        return slice_equal(a->media_session.action, b->media_session.action) && f64_option_equal(a->media_session.seconds, b->media_session.seconds);
    default:
        return true;
    }
}
int tap_form_compare(const struct tap_form *a, const struct tap_form *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TAP_FORM_PRESS_AT: {
        int order = (a->press_at.x > b->press_at.x) - (a->press_at.x < b->press_at.x);
        return order ? order : (a->press_at.y > b->press_at.y) - (a->press_at.y < b->press_at.y);
    }
    case TAP_FORM_DRAG_ENTER: {
        return (!a->drag_enter || !b->drag_enter ? !!a->drag_enter - !!b->drag_enter : drag_offer_compare(a->drag_enter, b->drag_enter));
    }
    case TAP_FORM_DROP: {
        int order = (!a->drop.offer || !b->drop.offer ? !!a->drop.offer - !!b->drop.offer : drag_offer_compare(a->drop.offer, b->drop.offer));
        return order ? order : (a->drop.refused > b->drop.refused) - (a->drop.refused < b->drop.refused);
    }
    case TAP_FORM_INTO: {
        return slice_compare(a->into, b->into);
    }
    case TAP_FORM_HISTORY: {
        return (a->history > b->history) - (a->history < b->history);
    }
    case TAP_FORM_PINCH: {
        int order = (a->pinch.scale > b->pinch.scale) - (a->pinch.scale < b->pinch.scale);
        return order ? order : f64_f64_pair_option_compare(a->pinch.at, b->pinch.at);
    }
    case TAP_FORM_WHEEL: {
        int order = (a->wheel.dx > b->wheel.dx) - (a->wheel.dx < b->wheel.dx);
        return order ? order : (a->wheel.dy > b->wheel.dy) - (a->wheel.dy < b->wheel.dy);
    }
    case TAP_FORM_MEDIA_SESSION: {
        int order = slice_compare(a->media_session.action, b->media_session.action);
        return order ? order : f64_option_compare(a->media_session.seconds, b->media_session.seconds);
    }
    default:
        return 0;
    }
}
struct drag_offer drag_offer_clone(const struct drag_offer *x) {
    struct drag_offer copy = *x;
    copy.files = slice_list_clone(copy.files);
    copy.items = slice_slice_pair_list_clone(copy.items);
    return copy;
}
bool drag_offer_equal(const struct drag_offer *a, const struct drag_offer *b) {
    return slice_list_equal(a->files, b->files) && slice_slice_pair_list_equal(a->items, b->items) && slice_option_equal(a->text, b->text) && slice_option_equal(a->url, b->url);
}
int drag_offer_compare(const struct drag_offer *a, const struct drag_offer *b) {
    int order = slice_list_compare(a->files, b->files);
    if (!order) order = slice_slice_pair_list_compare(a->items, b->items);
    if (!order) order = slice_option_compare(a->text, b->text);
    return order ? order : slice_option_compare(a->url, b->url);
}
struct secret_value secret_value_clone(const struct secret_value *x) {
    return *x;
}
bool secret_value_equal(const struct secret_value *a, const struct secret_value *b) {
    return slice_equal(a->value, b->value);
}
int secret_value_compare(const struct secret_value *a, const struct secret_value *b) {
    return slice_compare(a->value, b->value);
}
struct stream_event stream_event_clone(const struct stream_event *x) {
    return *x;
}
bool stream_event_equal(const struct stream_event *a, const struct stream_event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STREAM_EVENT_VALUE:
        return slice_equal(a->value, b->value);
    default:
        return true;
    }
}
int stream_event_compare(const struct stream_event *a, const struct stream_event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STREAM_EVENT_VALUE: {
        return slice_compare(a->value, b->value);
    }
    default:
        return 0;
    }
}
struct fetch_check fetch_check_clone(const struct fetch_check *x) {
    return *x;
}
bool fetch_check_equal(const struct fetch_check *a, const struct fetch_check *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FETCH_CHECK_TIMES:
        return a->times == b->times;
    case FETCH_CHECK_HAS_HEADER:
        return slice_equal(a->has_header, b->has_header);
    default:
        return true;
    }
}
int fetch_check_compare(const struct fetch_check *a, const struct fetch_check *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FETCH_CHECK_TIMES: {
        return (a->times > b->times) - (a->times < b->times);
    }
    case FETCH_CHECK_HAS_HEADER: {
        return slice_compare(a->has_header, b->has_header);
    }
    default:
        return 0;
    }
}
struct fetch_assertion fetch_assertion_clone(const struct fetch_assertion *x) {
    return *x;
}
bool fetch_assertion_equal(const struct fetch_assertion *a, const struct fetch_assertion *b) {
    return slice_equal(a->prefix, b->prefix) && slice_option_equal(a->method, b->method) && fetch_check_equal(&a->check, &b->check);
}
int fetch_assertion_compare(const struct fetch_assertion *a, const struct fetch_assertion *b) {
    int order = slice_compare(a->prefix, b->prefix);
    if (!order) order = slice_option_compare(a->method, b->method);
    return order ? order : fetch_check_compare(&a->check, &b->check);
}
struct call_failure call_failure_clone(const struct call_failure *x) {
    return *x;
}
bool call_failure_equal(const struct call_failure *a, const struct call_failure *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CALL_FAILURE_KIND:
        return a->kind_ == b->kind_;
    case CALL_FAILURE_ERROR:
        return slice_equal(a->error, b->error);
    default:
        return true;
    }
}
int call_failure_compare(const struct call_failure *a, const struct call_failure *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CALL_FAILURE_KIND: {
        return (a->kind_ > b->kind_) - (a->kind_ < b->kind_);
    }
    case CALL_FAILURE_ERROR: {
        return slice_compare(a->error, b->error);
    }
    default:
        return 0;
    }
}
struct test_decl test_decl_clone(const struct test_decl *x) {
    struct test_decl copy = *x;
    copy.hosts = slice_list_clone(copy.hosts);
    copy.steps = test_steps_step_list_clone(copy.steps);
    return copy;
}
bool test_decl_equal(const struct test_decl *a, const struct test_decl *b) {
    return slice_equal(a->name, b->name) && slice_list_equal(a->hosts, b->hosts) && test_steps_step_list_equal(a->steps, b->steps) && syntax_span_equal(a->span, b->span);
}
int test_decl_compare(const struct test_decl *a, const struct test_decl *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_list_compare(a->hosts, b->hosts);
    if (!order) order = test_steps_step_list_compare(a->steps, b->steps);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct layout_box layout_box_clone(const struct layout_box *x) {
    return *x;
}
bool layout_box_equal(const struct layout_box *a, const struct layout_box *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_BOX_LIVE:
        return slice_equal(a->live, b->live);
    case LAYOUT_BOX_REMEMBERED:
        return slice_equal(a->remembered, b->remembered);
    default:
        return true;
    }
}
int layout_box_compare(const struct layout_box *a, const struct layout_box *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_BOX_LIVE: {
        return slice_compare(a->live, b->live);
    }
    case LAYOUT_BOX_REMEMBERED: {
        return slice_compare(a->remembered, b->remembered);
    }
    default:
        return 0;
    }
}
struct layout_operand layout_operand_clone(const struct layout_operand *x) {
    return *x;
}
bool layout_operand_equal(const struct layout_operand *a, const struct layout_operand *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LAYOUT_OPERAND_POINTS:
        return a->points == b->points;
    case LAYOUT_OPERAND_BOX_MEASURE:
        return layout_box_equal(&a->box_measure.target, &b->box_measure.target) && slice_equal(a->box_measure.dimension, b->box_measure.dimension) && f64_option_equal(a->box_measure.offset, b->box_measure.offset);
    default:
        return true;
    }
}
int layout_operand_compare(const struct layout_operand *a, const struct layout_operand *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LAYOUT_OPERAND_POINTS: {
        return (a->points > b->points) - (a->points < b->points);
    }
    case LAYOUT_OPERAND_BOX_MEASURE: {
        int order = layout_box_compare(&a->box_measure.target, &b->box_measure.target);
        if (!order) order = slice_compare(a->box_measure.dimension, b->box_measure.dimension);
        return order ? order : f64_option_compare(a->box_measure.offset, b->box_measure.offset);
    }
    default:
        return 0;
    }
}
struct during_op_list during_op_list_clone(struct during_op_list x) {
    struct during_op_list copy = COPY(x);
    EACH (item, copy) *item = during_op_clone(item);
    return copy;
}
bool during_op_list_equal(struct during_op_list a, struct during_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(during_op_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int during_op_list_compare(struct during_op_list a, struct during_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = during_op_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct drag_leg_list drag_leg_list_clone(struct drag_leg_list x) {
    struct drag_leg_list copy = COPY(x);
    EACH (item, copy) *item = drag_leg_clone(item);
    return copy;
}
bool drag_leg_list_equal(struct drag_leg_list a, struct drag_leg_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(drag_leg_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int drag_leg_list_compare(struct drag_leg_list a, struct drag_leg_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = drag_leg_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_stream_event_pair_list u32_stream_event_pair_list_clone(struct u32_stream_event_pair_list x) {
    struct u32_stream_event_pair_list copy = COPY(x);
    return copy;
}
bool u32_stream_event_pair_list_equal(struct u32_stream_event_pair_list a, struct u32_stream_event_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_stream_event_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_stream_event_pair_list_compare(struct u32_stream_event_pair_list a, struct u32_stream_event_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_stream_event_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fetch_failure_option fetch_failure_option_clone(struct fetch_failure_option x) {
    return x;
}
bool fetch_failure_option_equal(struct fetch_failure_option a, struct fetch_failure_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int fetch_failure_option_compare(struct fetch_failure_option a, struct fetch_failure_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct test_steps_step test_steps_step_clone(const struct test_steps_step *x) {
    struct test_steps_step copy = *x;
    switch (copy.kind) {
    case TEST_STEPS_STEP_BURST:
        copy.burst.steps = test_steps_step_list_clone(copy.burst.steps);
        break;
    case TEST_STEPS_STEP_TAP:
        copy.tap.form = tap_form_clone(&copy.tap.form);
        break;
    case TEST_STEPS_STEP_TAP_REFUSAL:
        copy.tap_refusal.form = tap_form_clone(&copy.tap_refusal.form);
        break;
    case TEST_STEPS_STEP_DRAG:
        copy.drag.during = during_op_list_clone(copy.drag.during);
        copy.drag.path = drag_leg_list_clone(copy.drag.path);
        break;
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        copy.answer_events.events = u32_stream_event_pair_list_clone(copy.answer_events.events);
        break;
    case TEST_STEPS_STEP_ANSWER_FETCH:
        copy.answer_fetch.headers = slice_slice_pair_list_clone(copy.answer_fetch.headers);
        break;
    case TEST_STEPS_STEP_PICK:
        copy.pick.paths = slice_list_clone(copy.pick.paths);
        break;
    case TEST_STEPS_STEP_EXPECT_SENT:
        copy.expect_sent.value = expr_clone(&copy.expect_sent.value);
        break;
    case TEST_STEPS_STEP_EXPECT_STATE:
        copy.expect_state.value = expr_clone(&copy.expect_state.value);
        break;
    case TEST_STEPS_STEP_MIDI:
        copy.midi.step = midi_step_clone(&copy.midi.step);
        break;
    case TEST_STEPS_STEP_PERF:
        copy.perf.steps = test_steps_step_list_clone(copy.perf.steps);
        break;
    default:
        break;
    }
    return copy;
}
bool test_steps_step_equal(const struct test_steps_step *a, const struct test_steps_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TEST_STEPS_STEP_BURST:
        return test_steps_step_list_equal(a->burst.steps, b->burst.steps) && syntax_span_equal(a->burst.span, b->burst.span);
    case TEST_STEPS_STEP_TAP:
        return slice_equal(a->tap.target, b->tap.target) && tap_form_equal(&a->tap.form, &b->tap.form) && slice_equal(a->tap.modifiers, b->tap.modifiers) && syntax_span_equal(a->tap.span, b->tap.span);
    case TEST_STEPS_STEP_TAP_REFUSAL:
        return slice_equal(a->tap_refusal.target, b->tap_refusal.target) && tap_form_equal(&a->tap_refusal.form, &b->tap_refusal.form) && slice_equal(a->tap_refusal.modifiers, b->tap_refusal.modifiers) && syntax_span_equal(a->tap_refusal.span, b->tap_refusal.span);
    case TEST_STEPS_STEP_DRAG:
        return slice_equal(a->drag.target, b->drag.target) && a->drag.dx == b->drag.dx && a->drag.dy == b->drag.dy && slice_f64_f64_pair_option_pair_option_equal(a->drag.to, b->drag.to) && f64_f64_pair_option_equal(a->drag.from, b->drag.from) && a->drag.mouse == b->drag.mouse && slice_option_equal(a->drag.into, b->drag.into) && f64_option_equal(a->drag.press, b->drag.press) && f64_option_equal(a->drag.over, b->drag.over) && f64_option_equal(a->drag.hold, b->drag.hold) && during_op_list_equal(a->drag.during, b->drag.during) && drag_leg_list_equal(a->drag.path, b->drag.path) && syntax_span_equal(a->drag.span, b->drag.span);
    case TEST_STEPS_STEP_SIZE:
        return a->size.width == b->size.width && a->size.height == b->size.height && syntax_span_equal(a->size.span, b->size.span);
    case TEST_STEPS_STEP_STORED:
        return slice_equal(a->stored.name, b->stored.name) && slice_equal(a->stored.value, b->stored.value) && syntax_span_equal(a->stored.span, b->stored.span);
    case TEST_STEPS_STEP_STORED_SECRET:
        return slice_equal(a->stored_secret.name, b->stored_secret.name) && secret_value_equal(&a->stored_secret.value, &b->stored_secret.value) && syntax_span_equal(a->stored_secret.span, b->stored_secret.span);
    case TEST_STEPS_STEP_EXPECT_STORED_SECRET:
        return slice_equal(a->expect_stored_secret.name, b->expect_stored_secret.name) && syntax_span_equal(a->expect_stored_secret.span, b->expect_stored_secret.span);
    case TEST_STEPS_STEP_EPOCH:
        return slice_equal(a->epoch.value, b->epoch.value) && syntax_span_equal(a->epoch.span, b->epoch.span);
    case TEST_STEPS_STEP_TIME_ZONE:
        return slice_equal(a->time_zone.zone, b->time_zone.zone) && syntax_span_equal(a->time_zone.span, b->time_zone.span);
    case TEST_STEPS_STEP_AT:
        return slice_equal(a->at.location, b->at.location) && syntax_span_equal(a->at.span, b->at.span);
    case TEST_STEPS_STEP_LOCALE:
        return slice_equal(a->locale.tag, b->locale.tag) && syntax_span_equal(a->locale.span, b->locale.span);
    case TEST_STEPS_STEP_PREFER:
        return slice_equal(a->prefer.name, b->prefer.name) && slice_equal(a->prefer.value, b->prefer.value) && syntax_span_equal(a->prefer.span, b->prefer.span);
    case TEST_STEPS_STEP_BEFORE_DATA:
        return syntax_span_equal(a->before_data.span, b->before_data.span);
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        return slice_equal(a->answer_events.resource, b->answer_events.resource) && u32_stream_event_pair_list_equal(a->answer_events.events, b->answer_events.events) && syntax_span_equal(a->answer_events.span, b->answer_events.span);
    case TEST_STEPS_STEP_ANSWER_FETCH:
        return slice_equal(a->answer_fetch.prefix, b->answer_fetch.prefix) && slice_option_equal(a->answer_fetch.method, b->answer_fetch.method) && a->answer_fetch.status == b->answer_fetch.status && slice_slice_pair_list_equal(a->answer_fetch.headers, b->answer_fetch.headers) && slice_equal(a->answer_fetch.body, b->answer_fetch.body) && syntax_span_equal(a->answer_fetch.span, b->answer_fetch.span);
    case TEST_STEPS_STEP_FAIL_FETCH:
        return slice_equal(a->fail_fetch.prefix, b->fail_fetch.prefix) && fetch_failure_option_equal(a->fail_fetch.kind, b->fail_fetch.kind) && u32_option_equal(a->fail_fetch.times, b->fail_fetch.times) && syntax_span_equal(a->fail_fetch.span, b->fail_fetch.span);
    case TEST_STEPS_STEP_ANSWER_CALL:
        return slice_equal(a->answer_call.source, b->answer_call.source) && slice_equal(a->answer_call.body, b->answer_call.body) && syntax_span_equal(a->answer_call.span, b->answer_call.span);
    case TEST_STEPS_STEP_FAIL_CALL:
        return slice_equal(a->fail_call.source, b->fail_call.source) && call_failure_equal(&a->fail_call.kind, &b->fail_call.kind) && a->fail_call.times == b->fail_call.times && syntax_span_equal(a->fail_call.span, b->fail_call.span);
    case TEST_STEPS_STEP_FAIL_SECRET:
        return slice_equal(a->fail_secret.name, b->fail_secret.name) && syntax_span_equal(a->fail_secret.span, b->fail_secret.span);
    case TEST_STEPS_STEP_DEFER_SEND:
        return slice_equal(a->defer_send.slot, b->defer_send.slot) && syntax_span_equal(a->defer_send.span, b->defer_send.span);
    case TEST_STEPS_STEP_RELEASE_SEND:
        return slice_equal(a->release_send.slot, b->release_send.slot) && syntax_span_equal(a->release_send.span, b->release_send.span);
    case TEST_STEPS_STEP_EMIT:
        return slice_equal(a->emit.target, b->emit.target) && slice_equal(a->emit.event, b->emit.event) && slice_option_equal(a->emit.payload, b->emit.payload) && slice_option_equal(a->emit.held, b->emit.held) && a->emit.refused == b->emit.refused && syntax_span_equal(a->emit.span, b->emit.span);
    case TEST_STEPS_STEP_RELEASE_EMIT:
        return slice_equal(a->release_emit.name, b->release_emit.name) && a->release_emit.refused == b->release_emit.refused && syntax_span_equal(a->release_emit.span, b->release_emit.span);
    case TEST_STEPS_STEP_DEFER_FETCH:
        return slice_equal(a->defer_fetch.prefix, b->defer_fetch.prefix) && slice_option_equal(a->defer_fetch.method, b->defer_fetch.method) && syntax_span_equal(a->defer_fetch.span, b->defer_fetch.span);
    case TEST_STEPS_STEP_RELEASE_FETCH:
        return slice_equal(a->release_fetch.prefix, b->release_fetch.prefix) && slice_option_equal(a->release_fetch.method, b->release_fetch.method) && u32_option_equal(a->release_fetch.times, b->release_fetch.times) && syntax_span_equal(a->release_fetch.span, b->release_fetch.span);
    case TEST_STEPS_STEP_DEFER_CALL:
        return slice_equal(a->defer_call.source, b->defer_call.source) && syntax_span_equal(a->defer_call.span, b->defer_call.span);
    case TEST_STEPS_STEP_RELEASE_CALL:
        return slice_equal(a->release_call.source, b->release_call.source) && u32_option_equal(a->release_call.times, b->release_call.times) && syntax_span_equal(a->release_call.span, b->release_call.span);
    case TEST_STEPS_STEP_PASS_FETCH:
        return slice_equal(a->pass_fetch.prefix, b->pass_fetch.prefix) && syntax_span_equal(a->pass_fetch.span, b->pass_fetch.span);
    case TEST_STEPS_STEP_REQUEST:
        return slice_equal(a->request.method, b->request.method) && slice_equal(a->request.path, b->request.path) && slice_option_equal(a->request.body, b->request.body) && slice_option_equal(a->request.persona, b->request.persona) && u16_option_equal(a->request.status, b->request.status) && syntax_span_equal(a->request.span, b->request.span);
    case TEST_STEPS_STEP_FRESH:
        return slice_option_equal(a->fresh.seed, b->fresh.seed) && syntax_span_equal(a->fresh.span, b->fresh.span);
    case TEST_STEPS_STEP_SEED:
        return a->seed.seed == b->seed.seed && syntax_span_equal(a->seed.span, b->seed.span);
    case TEST_STEPS_STEP_TYPE:
        return slice_equal(a->type.target, b->type.target) && slice_equal(a->type.text, b->type.text) && a->type.append == b->type.append && syntax_span_equal(a->type.span, b->type.span);
    case TEST_STEPS_STEP_TYPE_REFUSAL:
        return slice_equal(a->type_refusal.target, b->type_refusal.target) && slice_equal(a->type_refusal.text, b->type_refusal.text) && a->type_refusal.append == b->type_refusal.append && syntax_span_equal(a->type_refusal.span, b->type_refusal.span);
    case TEST_STEPS_STEP_KEY:
        return slice_equal(a->key.target, b->key.target) && slice_equal(a->key.key, b->key.key) && slice_option_equal(a->key.phase, b->key.phase) && f64_option_equal(a->key.duration, b->key.duration) && syntax_span_equal(a->key.span, b->key.span);
    case TEST_STEPS_STEP_PICK:
        return slice_equal(a->pick.target, b->pick.target) && slice_list_equal(a->pick.paths, b->pick.paths) && syntax_span_equal(a->pick.span, b->pick.span);
    case TEST_STEPS_STEP_AUTHORIZE:
        return a->authorize.cancel == b->authorize.cancel && syntax_span_equal(a->authorize.span, b->authorize.span);
    case TEST_STEPS_STEP_CLIPBOARD:
        return slice_equal(a->clipboard.target, b->clipboard.target) && slice_equal(a->clipboard.edit, b->clipboard.edit) && slice_equal(a->clipboard.text, b->clipboard.text) && syntax_span_equal(a->clipboard.span, b->clipboard.span);
    case TEST_STEPS_STEP_CLOCK:
        return slice_equal(a->clock.arg, b->clock.arg) && syntax_span_equal(a->clock.span, b->clock.span);
    case TEST_STEPS_STEP_ROTATE:
        return slice_equal(a->rotate.orientation, b->rotate.orientation) && syntax_span_equal(a->rotate.span, b->rotate.span);
    case TEST_STEPS_STEP_FOLD:
        return a->fold.degrees == b->fold.degrees && syntax_span_equal(a->fold.span, b->fold.span);
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT:
        return f64_option_equal(a->keyboard_height.points, b->keyboard_height.points) && syntax_span_equal(a->keyboard_height.span, b->keyboard_height.span);
    case TEST_STEPS_STEP_AWAIT_KEYBOARD:
        return a->await_keyboard.overlap == b->await_keyboard.overlap && syntax_span_equal(a->await_keyboard.span, b->await_keyboard.span);
    case TEST_STEPS_STEP_RESIZE:
        return a->resize.width == b->resize.width && a->resize.height == b->resize.height && syntax_span_equal(a->resize.span, b->resize.span);
    case TEST_STEPS_STEP_SCREENSHOT:
        return slice_equal(a->screenshot.path, b->screenshot.path) && syntax_span_equal(a->screenshot.span, b->screenshot.span);
    case TEST_STEPS_STEP_SCREENSHOT_REGION:
        return slice_equal(a->screenshot_region.target, b->screenshot_region.target) && u32_x4_equal(&a->screenshot_region.rect, &b->screenshot_region.rect) && slice_equal(a->screenshot_region.name, b->screenshot_region.name) && u8_option_equal(a->screenshot_region.within, b->screenshot_region.within) && syntax_span_equal(a->screenshot_region.span, b->screenshot_region.span);
    case TEST_STEPS_STEP_EXPECT_REFUSAL:
        return slice_equal(a->expect_refusal.target, b->expect_refusal.target) && syntax_span_equal(a->expect_refusal.span, b->expect_refusal.span);
    case TEST_STEPS_STEP_EXPECT_TREE:
        return slice_equal(a->expect_tree.target, b->expect_tree.target) && a->expect_tree.present == b->expect_tree.present && syntax_span_equal(a->expect_tree.span, b->expect_tree.span);
    case TEST_STEPS_STEP_EXPECT_DISABLED:
        return slice_equal(a->expect_disabled.target, b->expect_disabled.target) && a->expect_disabled.disabled == b->expect_disabled.disabled && syntax_span_equal(a->expect_disabled.span, b->expect_disabled.span);
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
        return slice_equal(a->expect_focused.target, b->expect_focused.target) && syntax_span_equal(a->expect_focused.span, b->expect_focused.span);
    case TEST_STEPS_STEP_REMEMBER_LAYOUT:
        return slice_equal(a->remember_layout.target, b->remember_layout.target) && slice_equal(a->remember_layout.name, b->remember_layout.name) && syntax_span_equal(a->remember_layout.span, b->remember_layout.span);
    case TEST_STEPS_STEP_EXPECT_LAYOUT:
        return layout_box_equal(&a->expect_layout.target, &b->expect_layout.target) && slice_equal(a->expect_layout.dimension, b->expect_layout.dimension) && a->expect_layout.comparison == b->expect_layout.comparison && layout_operand_equal(&a->expect_layout.value, &b->expect_layout.value) && f64_option_equal(a->expect_layout.tolerance, b->expect_layout.tolerance) && syntax_span_equal(a->expect_layout.span, b->expect_layout.span);
    case TEST_STEPS_STEP_EXPECT_TEXT:
        return slice_equal(a->expect_text.target, b->expect_text.target) && slice_equal(a->expect_text.value, b->expect_text.value) && syntax_span_equal(a->expect_text.span, b->expect_text.span);
    case TEST_STEPS_STEP_DISMISS_BROWSER:
        return syntax_span_equal(a->dismiss_browser.span, b->dismiss_browser.span);
    case TEST_STEPS_STEP_SCROLL:
        return slice_equal(a->scroll.target, b->scroll.target) && syntax_span_equal(a->scroll.span, b->scroll.span);
    case TEST_STEPS_STEP_EXPECT_SENT:
        return slice_equal(a->expect_sent.path, b->expect_sent.path) && expr_equal(&a->expect_sent.value, &b->expect_sent.value) && syntax_span_equal(a->expect_sent.span, b->expect_sent.span);
    case TEST_STEPS_STEP_EXPECT_NAME:
        return slice_equal(a->expect_name.target, b->expect_name.target) && slice_equal(a->expect_name.value, b->expect_name.value) && syntax_span_equal(a->expect_name.span, b->expect_name.span);
    case TEST_STEPS_STEP_EXPECT_DRAG:
        return slice_equal(a->expect_drag.target, b->expect_drag.target) && slice_option_equal(a->expect_drag.kind, b->expect_drag.kind) && a->expect_drag.present == b->expect_drag.present && slice_option_equal(a->expect_drag.value, b->expect_drag.value) && slice_option_equal(a->expect_drag.name, b->expect_drag.name) && syntax_span_equal(a->expect_drag.span, b->expect_drag.span);
    case TEST_STEPS_STEP_RELOAD:
        return syntax_span_equal(a->reload.span, b->reload.span);
    case TEST_STEPS_STEP_CLOSE:
        return syntax_span_equal(a->close.span, b->close.span);
    case TEST_STEPS_STEP_BACK:
        return syntax_span_equal(a->back.span, b->back.span);
    case TEST_STEPS_STEP_EXPECT_STATE:
        return slice_equal(a->expect_state.name, b->expect_state.name) && a->expect_state.comparison == b->expect_state.comparison && expr_equal(&a->expect_state.value, &b->expect_state.value) && syntax_span_equal(a->expect_state.span, b->expect_state.span);
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION:
        return slice_equal(a->expect_media_session.field, b->expect_media_session.field) && slice_option_equal(a->expect_media_session.value, b->expect_media_session.value) && syntax_span_equal(a->expect_media_session.span, b->expect_media_session.span);
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION:
        return slice_equal(a->expect_media_session_action.action, b->expect_media_session_action.action) && a->expect_media_session_action.present == b->expect_media_session_action.present && syntax_span_equal(a->expect_media_session_action.span, b->expect_media_session_action.span);
    case TEST_STEPS_STEP_EXPECT_SOUND:
        return slice_equal(a->expect_sound.src, b->expect_sound.src) && a->expect_sound.present == b->expect_sound.present && f64_option_equal(a->expect_sound.at, b->expect_sound.at) && f64_option_equal(a->expect_sound.gain, b->expect_sound.gain) && f64_option_equal(a->expect_sound.ends, b->expect_sound.ends) && f64_option_equal(a->expect_sound.playback_rate, b->expect_sound.playback_rate) && f64_option_equal(a->expect_sound.pan, b->expect_sound.pan) && slice_option_equal(a->expect_sound.by, b->expect_sound.by) && syntax_span_equal(a->expect_sound.span, b->expect_sound.span);
    case TEST_STEPS_STEP_EXPECT_WAKELOCK:
        return a->expect_wakelock.held == b->expect_wakelock.held && syntax_span_equal(a->expect_wakelock.span, b->expect_wakelock.span);
    case TEST_STEPS_STEP_MIDI:
        return midi_step_equal(&a->midi.step, &b->midi.step) && syntax_span_equal(a->midi.span, b->midi.span);
    case TEST_STEPS_STEP_PERF:
        return test_steps_step_list_equal(a->perf.steps, b->perf.steps) && syntax_span_equal(a->perf.span, b->perf.span);
    case TEST_STEPS_STEP_EXPECT_PERF:
        return slice_equal(a->expect_perf.subject, b->expect_perf.subject) && slice_equal(a->expect_perf.target, b->expect_perf.target) && a->expect_perf.at_most == b->expect_perf.at_most && a->expect_perf.value == b->expect_perf.value && syntax_span_equal(a->expect_perf.span, b->expect_perf.span);
    case TEST_STEPS_STEP_EXPECT_FETCH:
        return fetch_assertion_equal(&a->expect_fetch.assertion, &b->expect_fetch.assertion) && syntax_span_equal(a->expect_fetch.span, b->expect_fetch.span);
    case TEST_STEPS_STEP_EXPECT_REQUEST:
        return slice_equal(a->expect_request.method, b->expect_request.method) && slice_equal(a->expect_request.url, b->expect_request.url) && slice_option_equal(a->expect_request.body, b->expect_request.body) && syntax_span_equal(a->expect_request.span, b->expect_request.span);
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        return syntax_span_equal(a->expect_no_requests.span, b->expect_no_requests.span);
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES:
        return syntax_span_equal(a->expect_no_failures.span, b->expect_no_failures.span);
    default:
        return true;
    }
}
int test_steps_step_compare(const struct test_steps_step *a, const struct test_steps_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TEST_STEPS_STEP_BURST: {
        int order = test_steps_step_list_compare(a->burst.steps, b->burst.steps);
        return order ? order : syntax_span_compare(a->burst.span, b->burst.span);
    }
    case TEST_STEPS_STEP_TAP: {
        int order = slice_compare(a->tap.target, b->tap.target);
        if (!order) order = tap_form_compare(&a->tap.form, &b->tap.form);
        if (!order) order = slice_compare(a->tap.modifiers, b->tap.modifiers);
        return order ? order : syntax_span_compare(a->tap.span, b->tap.span);
    }
    case TEST_STEPS_STEP_TAP_REFUSAL: {
        int order = slice_compare(a->tap_refusal.target, b->tap_refusal.target);
        if (!order) order = tap_form_compare(&a->tap_refusal.form, &b->tap_refusal.form);
        if (!order) order = slice_compare(a->tap_refusal.modifiers, b->tap_refusal.modifiers);
        return order ? order : syntax_span_compare(a->tap_refusal.span, b->tap_refusal.span);
    }
    case TEST_STEPS_STEP_DRAG: {
        int order = slice_compare(a->drag.target, b->drag.target);
        if (!order) order = (a->drag.dx > b->drag.dx) - (a->drag.dx < b->drag.dx);
        if (!order) order = (a->drag.dy > b->drag.dy) - (a->drag.dy < b->drag.dy);
        if (!order) order = slice_f64_f64_pair_option_pair_option_compare(a->drag.to, b->drag.to);
        if (!order) order = f64_f64_pair_option_compare(a->drag.from, b->drag.from);
        if (!order) order = (a->drag.mouse > b->drag.mouse) - (a->drag.mouse < b->drag.mouse);
        if (!order) order = slice_option_compare(a->drag.into, b->drag.into);
        if (!order) order = f64_option_compare(a->drag.press, b->drag.press);
        if (!order) order = f64_option_compare(a->drag.over, b->drag.over);
        if (!order) order = f64_option_compare(a->drag.hold, b->drag.hold);
        if (!order) order = during_op_list_compare(a->drag.during, b->drag.during);
        if (!order) order = drag_leg_list_compare(a->drag.path, b->drag.path);
        return order ? order : syntax_span_compare(a->drag.span, b->drag.span);
    }
    case TEST_STEPS_STEP_SIZE: {
        int order = (a->size.width > b->size.width) - (a->size.width < b->size.width);
        if (!order) order = (a->size.height > b->size.height) - (a->size.height < b->size.height);
        return order ? order : syntax_span_compare(a->size.span, b->size.span);
    }
    case TEST_STEPS_STEP_STORED: {
        int order = slice_compare(a->stored.name, b->stored.name);
        if (!order) order = slice_compare(a->stored.value, b->stored.value);
        return order ? order : syntax_span_compare(a->stored.span, b->stored.span);
    }
    case TEST_STEPS_STEP_STORED_SECRET: {
        int order = slice_compare(a->stored_secret.name, b->stored_secret.name);
        if (!order) order = secret_value_compare(&a->stored_secret.value, &b->stored_secret.value);
        return order ? order : syntax_span_compare(a->stored_secret.span, b->stored_secret.span);
    }
    case TEST_STEPS_STEP_EXPECT_STORED_SECRET: {
        int order = slice_compare(a->expect_stored_secret.name, b->expect_stored_secret.name);
        return order ? order : syntax_span_compare(a->expect_stored_secret.span, b->expect_stored_secret.span);
    }
    case TEST_STEPS_STEP_EPOCH: {
        int order = slice_compare(a->epoch.value, b->epoch.value);
        return order ? order : syntax_span_compare(a->epoch.span, b->epoch.span);
    }
    case TEST_STEPS_STEP_TIME_ZONE: {
        int order = slice_compare(a->time_zone.zone, b->time_zone.zone);
        return order ? order : syntax_span_compare(a->time_zone.span, b->time_zone.span);
    }
    case TEST_STEPS_STEP_AT: {
        int order = slice_compare(a->at.location, b->at.location);
        return order ? order : syntax_span_compare(a->at.span, b->at.span);
    }
    case TEST_STEPS_STEP_LOCALE: {
        int order = slice_compare(a->locale.tag, b->locale.tag);
        return order ? order : syntax_span_compare(a->locale.span, b->locale.span);
    }
    case TEST_STEPS_STEP_PREFER: {
        int order = slice_compare(a->prefer.name, b->prefer.name);
        if (!order) order = slice_compare(a->prefer.value, b->prefer.value);
        return order ? order : syntax_span_compare(a->prefer.span, b->prefer.span);
    }
    case TEST_STEPS_STEP_BEFORE_DATA: {
        return syntax_span_compare(a->before_data.span, b->before_data.span);
    }
    case TEST_STEPS_STEP_ANSWER_EVENTS: {
        int order = slice_compare(a->answer_events.resource, b->answer_events.resource);
        if (!order) order = u32_stream_event_pair_list_compare(a->answer_events.events, b->answer_events.events);
        return order ? order : syntax_span_compare(a->answer_events.span, b->answer_events.span);
    }
    case TEST_STEPS_STEP_ANSWER_FETCH: {
        int order = slice_compare(a->answer_fetch.prefix, b->answer_fetch.prefix);
        if (!order) order = slice_option_compare(a->answer_fetch.method, b->answer_fetch.method);
        if (!order) order = (a->answer_fetch.status > b->answer_fetch.status) - (a->answer_fetch.status < b->answer_fetch.status);
        if (!order) order = slice_slice_pair_list_compare(a->answer_fetch.headers, b->answer_fetch.headers);
        if (!order) order = slice_compare(a->answer_fetch.body, b->answer_fetch.body);
        return order ? order : syntax_span_compare(a->answer_fetch.span, b->answer_fetch.span);
    }
    case TEST_STEPS_STEP_FAIL_FETCH: {
        int order = slice_compare(a->fail_fetch.prefix, b->fail_fetch.prefix);
        if (!order) order = fetch_failure_option_compare(a->fail_fetch.kind, b->fail_fetch.kind);
        if (!order) order = u32_option_compare(a->fail_fetch.times, b->fail_fetch.times);
        return order ? order : syntax_span_compare(a->fail_fetch.span, b->fail_fetch.span);
    }
    case TEST_STEPS_STEP_ANSWER_CALL: {
        int order = slice_compare(a->answer_call.source, b->answer_call.source);
        if (!order) order = slice_compare(a->answer_call.body, b->answer_call.body);
        return order ? order : syntax_span_compare(a->answer_call.span, b->answer_call.span);
    }
    case TEST_STEPS_STEP_FAIL_CALL: {
        int order = slice_compare(a->fail_call.source, b->fail_call.source);
        if (!order) order = call_failure_compare(&a->fail_call.kind, &b->fail_call.kind);
        if (!order) order = (a->fail_call.times > b->fail_call.times) - (a->fail_call.times < b->fail_call.times);
        return order ? order : syntax_span_compare(a->fail_call.span, b->fail_call.span);
    }
    case TEST_STEPS_STEP_FAIL_SECRET: {
        int order = slice_compare(a->fail_secret.name, b->fail_secret.name);
        return order ? order : syntax_span_compare(a->fail_secret.span, b->fail_secret.span);
    }
    case TEST_STEPS_STEP_DEFER_SEND: {
        int order = slice_compare(a->defer_send.slot, b->defer_send.slot);
        return order ? order : syntax_span_compare(a->defer_send.span, b->defer_send.span);
    }
    case TEST_STEPS_STEP_RELEASE_SEND: {
        int order = slice_compare(a->release_send.slot, b->release_send.slot);
        return order ? order : syntax_span_compare(a->release_send.span, b->release_send.span);
    }
    case TEST_STEPS_STEP_EMIT: {
        int order = slice_compare(a->emit.target, b->emit.target);
        if (!order) order = slice_compare(a->emit.event, b->emit.event);
        if (!order) order = slice_option_compare(a->emit.payload, b->emit.payload);
        if (!order) order = slice_option_compare(a->emit.held, b->emit.held);
        if (!order) order = (a->emit.refused > b->emit.refused) - (a->emit.refused < b->emit.refused);
        return order ? order : syntax_span_compare(a->emit.span, b->emit.span);
    }
    case TEST_STEPS_STEP_RELEASE_EMIT: {
        int order = slice_compare(a->release_emit.name, b->release_emit.name);
        if (!order) order = (a->release_emit.refused > b->release_emit.refused) - (a->release_emit.refused < b->release_emit.refused);
        return order ? order : syntax_span_compare(a->release_emit.span, b->release_emit.span);
    }
    case TEST_STEPS_STEP_DEFER_FETCH: {
        int order = slice_compare(a->defer_fetch.prefix, b->defer_fetch.prefix);
        if (!order) order = slice_option_compare(a->defer_fetch.method, b->defer_fetch.method);
        return order ? order : syntax_span_compare(a->defer_fetch.span, b->defer_fetch.span);
    }
    case TEST_STEPS_STEP_RELEASE_FETCH: {
        int order = slice_compare(a->release_fetch.prefix, b->release_fetch.prefix);
        if (!order) order = slice_option_compare(a->release_fetch.method, b->release_fetch.method);
        if (!order) order = u32_option_compare(a->release_fetch.times, b->release_fetch.times);
        return order ? order : syntax_span_compare(a->release_fetch.span, b->release_fetch.span);
    }
    case TEST_STEPS_STEP_DEFER_CALL: {
        int order = slice_compare(a->defer_call.source, b->defer_call.source);
        return order ? order : syntax_span_compare(a->defer_call.span, b->defer_call.span);
    }
    case TEST_STEPS_STEP_RELEASE_CALL: {
        int order = slice_compare(a->release_call.source, b->release_call.source);
        if (!order) order = u32_option_compare(a->release_call.times, b->release_call.times);
        return order ? order : syntax_span_compare(a->release_call.span, b->release_call.span);
    }
    case TEST_STEPS_STEP_PASS_FETCH: {
        int order = slice_compare(a->pass_fetch.prefix, b->pass_fetch.prefix);
        return order ? order : syntax_span_compare(a->pass_fetch.span, b->pass_fetch.span);
    }
    case TEST_STEPS_STEP_REQUEST: {
        int order = slice_compare(a->request.method, b->request.method);
        if (!order) order = slice_compare(a->request.path, b->request.path);
        if (!order) order = slice_option_compare(a->request.body, b->request.body);
        if (!order) order = slice_option_compare(a->request.persona, b->request.persona);
        if (!order) order = u16_option_compare(a->request.status, b->request.status);
        return order ? order : syntax_span_compare(a->request.span, b->request.span);
    }
    case TEST_STEPS_STEP_FRESH: {
        int order = slice_option_compare(a->fresh.seed, b->fresh.seed);
        return order ? order : syntax_span_compare(a->fresh.span, b->fresh.span);
    }
    case TEST_STEPS_STEP_SEED: {
        int order = (a->seed.seed > b->seed.seed) - (a->seed.seed < b->seed.seed);
        return order ? order : syntax_span_compare(a->seed.span, b->seed.span);
    }
    case TEST_STEPS_STEP_TYPE: {
        int order = slice_compare(a->type.target, b->type.target);
        if (!order) order = slice_compare(a->type.text, b->type.text);
        if (!order) order = (a->type.append > b->type.append) - (a->type.append < b->type.append);
        return order ? order : syntax_span_compare(a->type.span, b->type.span);
    }
    case TEST_STEPS_STEP_TYPE_REFUSAL: {
        int order = slice_compare(a->type_refusal.target, b->type_refusal.target);
        if (!order) order = slice_compare(a->type_refusal.text, b->type_refusal.text);
        if (!order) order = (a->type_refusal.append > b->type_refusal.append) - (a->type_refusal.append < b->type_refusal.append);
        return order ? order : syntax_span_compare(a->type_refusal.span, b->type_refusal.span);
    }
    case TEST_STEPS_STEP_KEY: {
        int order = slice_compare(a->key.target, b->key.target);
        if (!order) order = slice_compare(a->key.key, b->key.key);
        if (!order) order = slice_option_compare(a->key.phase, b->key.phase);
        if (!order) order = f64_option_compare(a->key.duration, b->key.duration);
        return order ? order : syntax_span_compare(a->key.span, b->key.span);
    }
    case TEST_STEPS_STEP_PICK: {
        int order = slice_compare(a->pick.target, b->pick.target);
        if (!order) order = slice_list_compare(a->pick.paths, b->pick.paths);
        return order ? order : syntax_span_compare(a->pick.span, b->pick.span);
    }
    case TEST_STEPS_STEP_AUTHORIZE: {
        int order = (a->authorize.cancel > b->authorize.cancel) - (a->authorize.cancel < b->authorize.cancel);
        return order ? order : syntax_span_compare(a->authorize.span, b->authorize.span);
    }
    case TEST_STEPS_STEP_CLIPBOARD: {
        int order = slice_compare(a->clipboard.target, b->clipboard.target);
        if (!order) order = slice_compare(a->clipboard.edit, b->clipboard.edit);
        if (!order) order = slice_compare(a->clipboard.text, b->clipboard.text);
        return order ? order : syntax_span_compare(a->clipboard.span, b->clipboard.span);
    }
    case TEST_STEPS_STEP_CLOCK: {
        int order = slice_compare(a->clock.arg, b->clock.arg);
        return order ? order : syntax_span_compare(a->clock.span, b->clock.span);
    }
    case TEST_STEPS_STEP_ROTATE: {
        int order = slice_compare(a->rotate.orientation, b->rotate.orientation);
        return order ? order : syntax_span_compare(a->rotate.span, b->rotate.span);
    }
    case TEST_STEPS_STEP_FOLD: {
        int order = (a->fold.degrees > b->fold.degrees) - (a->fold.degrees < b->fold.degrees);
        return order ? order : syntax_span_compare(a->fold.span, b->fold.span);
    }
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT: {
        int order = f64_option_compare(a->keyboard_height.points, b->keyboard_height.points);
        return order ? order : syntax_span_compare(a->keyboard_height.span, b->keyboard_height.span);
    }
    case TEST_STEPS_STEP_AWAIT_KEYBOARD: {
        int order = (a->await_keyboard.overlap > b->await_keyboard.overlap) - (a->await_keyboard.overlap < b->await_keyboard.overlap);
        return order ? order : syntax_span_compare(a->await_keyboard.span, b->await_keyboard.span);
    }
    case TEST_STEPS_STEP_RESIZE: {
        int order = (a->resize.width > b->resize.width) - (a->resize.width < b->resize.width);
        if (!order) order = (a->resize.height > b->resize.height) - (a->resize.height < b->resize.height);
        return order ? order : syntax_span_compare(a->resize.span, b->resize.span);
    }
    case TEST_STEPS_STEP_SCREENSHOT: {
        int order = slice_compare(a->screenshot.path, b->screenshot.path);
        return order ? order : syntax_span_compare(a->screenshot.span, b->screenshot.span);
    }
    case TEST_STEPS_STEP_SCREENSHOT_REGION: {
        int order = slice_compare(a->screenshot_region.target, b->screenshot_region.target);
        if (!order) order = u32_x4_compare(&a->screenshot_region.rect, &b->screenshot_region.rect);
        if (!order) order = slice_compare(a->screenshot_region.name, b->screenshot_region.name);
        if (!order) order = u8_option_compare(a->screenshot_region.within, b->screenshot_region.within);
        return order ? order : syntax_span_compare(a->screenshot_region.span, b->screenshot_region.span);
    }
    case TEST_STEPS_STEP_EXPECT_REFUSAL: {
        int order = slice_compare(a->expect_refusal.target, b->expect_refusal.target);
        return order ? order : syntax_span_compare(a->expect_refusal.span, b->expect_refusal.span);
    }
    case TEST_STEPS_STEP_EXPECT_TREE: {
        int order = slice_compare(a->expect_tree.target, b->expect_tree.target);
        if (!order) order = (a->expect_tree.present > b->expect_tree.present) - (a->expect_tree.present < b->expect_tree.present);
        return order ? order : syntax_span_compare(a->expect_tree.span, b->expect_tree.span);
    }
    case TEST_STEPS_STEP_EXPECT_DISABLED: {
        int order = slice_compare(a->expect_disabled.target, b->expect_disabled.target);
        if (!order) order = (a->expect_disabled.disabled > b->expect_disabled.disabled) - (a->expect_disabled.disabled < b->expect_disabled.disabled);
        return order ? order : syntax_span_compare(a->expect_disabled.span, b->expect_disabled.span);
    }
    case TEST_STEPS_STEP_EXPECT_FOCUSED: {
        int order = slice_compare(a->expect_focused.target, b->expect_focused.target);
        return order ? order : syntax_span_compare(a->expect_focused.span, b->expect_focused.span);
    }
    case TEST_STEPS_STEP_REMEMBER_LAYOUT: {
        int order = slice_compare(a->remember_layout.target, b->remember_layout.target);
        if (!order) order = slice_compare(a->remember_layout.name, b->remember_layout.name);
        return order ? order : syntax_span_compare(a->remember_layout.span, b->remember_layout.span);
    }
    case TEST_STEPS_STEP_EXPECT_LAYOUT: {
        int order = layout_box_compare(&a->expect_layout.target, &b->expect_layout.target);
        if (!order) order = slice_compare(a->expect_layout.dimension, b->expect_layout.dimension);
        if (!order) order = (a->expect_layout.comparison > b->expect_layout.comparison) - (a->expect_layout.comparison < b->expect_layout.comparison);
        if (!order) order = layout_operand_compare(&a->expect_layout.value, &b->expect_layout.value);
        if (!order) order = f64_option_compare(a->expect_layout.tolerance, b->expect_layout.tolerance);
        return order ? order : syntax_span_compare(a->expect_layout.span, b->expect_layout.span);
    }
    case TEST_STEPS_STEP_EXPECT_TEXT: {
        int order = slice_compare(a->expect_text.target, b->expect_text.target);
        if (!order) order = slice_compare(a->expect_text.value, b->expect_text.value);
        return order ? order : syntax_span_compare(a->expect_text.span, b->expect_text.span);
    }
    case TEST_STEPS_STEP_DISMISS_BROWSER: {
        return syntax_span_compare(a->dismiss_browser.span, b->dismiss_browser.span);
    }
    case TEST_STEPS_STEP_SCROLL: {
        int order = slice_compare(a->scroll.target, b->scroll.target);
        return order ? order : syntax_span_compare(a->scroll.span, b->scroll.span);
    }
    case TEST_STEPS_STEP_EXPECT_SENT: {
        int order = slice_compare(a->expect_sent.path, b->expect_sent.path);
        if (!order) order = expr_compare(&a->expect_sent.value, &b->expect_sent.value);
        return order ? order : syntax_span_compare(a->expect_sent.span, b->expect_sent.span);
    }
    case TEST_STEPS_STEP_EXPECT_NAME: {
        int order = slice_compare(a->expect_name.target, b->expect_name.target);
        if (!order) order = slice_compare(a->expect_name.value, b->expect_name.value);
        return order ? order : syntax_span_compare(a->expect_name.span, b->expect_name.span);
    }
    case TEST_STEPS_STEP_EXPECT_DRAG: {
        int order = slice_compare(a->expect_drag.target, b->expect_drag.target);
        if (!order) order = slice_option_compare(a->expect_drag.kind, b->expect_drag.kind);
        if (!order) order = (a->expect_drag.present > b->expect_drag.present) - (a->expect_drag.present < b->expect_drag.present);
        if (!order) order = slice_option_compare(a->expect_drag.value, b->expect_drag.value);
        if (!order) order = slice_option_compare(a->expect_drag.name, b->expect_drag.name);
        return order ? order : syntax_span_compare(a->expect_drag.span, b->expect_drag.span);
    }
    case TEST_STEPS_STEP_RELOAD: {
        return syntax_span_compare(a->reload.span, b->reload.span);
    }
    case TEST_STEPS_STEP_CLOSE: {
        return syntax_span_compare(a->close.span, b->close.span);
    }
    case TEST_STEPS_STEP_BACK: {
        return syntax_span_compare(a->back.span, b->back.span);
    }
    case TEST_STEPS_STEP_EXPECT_STATE: {
        int order = slice_compare(a->expect_state.name, b->expect_state.name);
        if (!order) order = (a->expect_state.comparison > b->expect_state.comparison) - (a->expect_state.comparison < b->expect_state.comparison);
        if (!order) order = expr_compare(&a->expect_state.value, &b->expect_state.value);
        return order ? order : syntax_span_compare(a->expect_state.span, b->expect_state.span);
    }
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION: {
        int order = slice_compare(a->expect_media_session.field, b->expect_media_session.field);
        if (!order) order = slice_option_compare(a->expect_media_session.value, b->expect_media_session.value);
        return order ? order : syntax_span_compare(a->expect_media_session.span, b->expect_media_session.span);
    }
    case TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION: {
        int order = slice_compare(a->expect_media_session_action.action, b->expect_media_session_action.action);
        if (!order) order = (a->expect_media_session_action.present > b->expect_media_session_action.present) - (a->expect_media_session_action.present < b->expect_media_session_action.present);
        return order ? order : syntax_span_compare(a->expect_media_session_action.span, b->expect_media_session_action.span);
    }
    case TEST_STEPS_STEP_EXPECT_SOUND: {
        int order = slice_compare(a->expect_sound.src, b->expect_sound.src);
        if (!order) order = (a->expect_sound.present > b->expect_sound.present) - (a->expect_sound.present < b->expect_sound.present);
        if (!order) order = f64_option_compare(a->expect_sound.at, b->expect_sound.at);
        if (!order) order = f64_option_compare(a->expect_sound.gain, b->expect_sound.gain);
        if (!order) order = f64_option_compare(a->expect_sound.ends, b->expect_sound.ends);
        if (!order) order = f64_option_compare(a->expect_sound.playback_rate, b->expect_sound.playback_rate);
        if (!order) order = f64_option_compare(a->expect_sound.pan, b->expect_sound.pan);
        if (!order) order = slice_option_compare(a->expect_sound.by, b->expect_sound.by);
        return order ? order : syntax_span_compare(a->expect_sound.span, b->expect_sound.span);
    }
    case TEST_STEPS_STEP_EXPECT_WAKELOCK: {
        int order = (a->expect_wakelock.held > b->expect_wakelock.held) - (a->expect_wakelock.held < b->expect_wakelock.held);
        return order ? order : syntax_span_compare(a->expect_wakelock.span, b->expect_wakelock.span);
    }
    case TEST_STEPS_STEP_MIDI: {
        int order = midi_step_compare(&a->midi.step, &b->midi.step);
        return order ? order : syntax_span_compare(a->midi.span, b->midi.span);
    }
    case TEST_STEPS_STEP_PERF: {
        int order = test_steps_step_list_compare(a->perf.steps, b->perf.steps);
        return order ? order : syntax_span_compare(a->perf.span, b->perf.span);
    }
    case TEST_STEPS_STEP_EXPECT_PERF: {
        int order = slice_compare(a->expect_perf.subject, b->expect_perf.subject);
        if (!order) order = slice_compare(a->expect_perf.target, b->expect_perf.target);
        if (!order) order = (a->expect_perf.at_most > b->expect_perf.at_most) - (a->expect_perf.at_most < b->expect_perf.at_most);
        if (!order) order = (a->expect_perf.value > b->expect_perf.value) - (a->expect_perf.value < b->expect_perf.value);
        return order ? order : syntax_span_compare(a->expect_perf.span, b->expect_perf.span);
    }
    case TEST_STEPS_STEP_EXPECT_FETCH: {
        int order = fetch_assertion_compare(&a->expect_fetch.assertion, &b->expect_fetch.assertion);
        return order ? order : syntax_span_compare(a->expect_fetch.span, b->expect_fetch.span);
    }
    case TEST_STEPS_STEP_EXPECT_REQUEST: {
        int order = slice_compare(a->expect_request.method, b->expect_request.method);
        if (!order) order = slice_compare(a->expect_request.url, b->expect_request.url);
        if (!order) order = slice_option_compare(a->expect_request.body, b->expect_request.body);
        return order ? order : syntax_span_compare(a->expect_request.span, b->expect_request.span);
    }
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS: {
        return syntax_span_compare(a->expect_no_requests.span, b->expect_no_requests.span);
    }
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES: {
        return syntax_span_compare(a->expect_no_failures.span, b->expect_no_failures.span);
    }
    default:
        return 0;
    }
}
struct drag_leg drag_leg_clone(const struct drag_leg *x) {
    struct drag_leg copy = *x;
    copy.during = during_op_list_clone(copy.during);
    return copy;
}
bool drag_leg_equal(const struct drag_leg *a, const struct drag_leg *b) {
    return a->dx == b->dx && a->dy == b->dy && f64_option_equal(a->over, b->over) && f64_option_equal(a->hold, b->hold) && during_op_list_equal(a->during, b->during);
}
int drag_leg_compare(const struct drag_leg *a, const struct drag_leg *b) {
    int order = (a->dx > b->dx) - (a->dx < b->dx);
    if (!order) order = (a->dy > b->dy) - (a->dy < b->dy);
    if (!order) order = f64_option_compare(a->over, b->over);
    if (!order) order = f64_option_compare(a->hold, b->hold);
    return order ? order : during_op_list_compare(a->during, b->during);
}
struct during_op during_op_clone(const struct during_op *x) {
    struct during_op copy = *x;
    switch (copy.kind) {
    case DURING_OP_EXPECT:
        copy.expect = copy.expect ? BOX(test_steps_step_clone(copy.expect)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool during_op_equal(const struct during_op *a, const struct during_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DURING_OP_READ:
        return slice_equal(a->read, b->read);
    case DURING_OP_EXPECT:
        return (a->expect == b->expect || (a->expect && b->expect && test_steps_step_equal(a->expect, b->expect)));
    default:
        return true;
    }
}
int during_op_compare(const struct during_op *a, const struct during_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DURING_OP_READ: {
        return slice_compare(a->read, b->read);
    }
    case DURING_OP_EXPECT: {
        return (!a->expect || !b->expect ? !!a->expect - !!b->expect : test_steps_step_compare(a->expect, b->expect));
    }
    default:
        return 0;
    }
}
struct tool tool_clone(const struct tool *x) {
    struct tool copy = *x;
    copy.returns = expr_option_clone(copy.returns);
    copy.fails = expr_option_clone(copy.fails);
    copy.available = expr_option_clone(copy.available);
    return copy;
}
bool tool_equal(const struct tool *a, const struct tool *b) {
    return slice_equal(a->name, b->name) && a->consequence == b->consequence && a->additive == b->additive && a->idempotent == b->idempotent && a->closed == b->closed && slice_equal(a->description, b->description) && slice_syntax_span_pair_equal(&a->action, &b->action) && expr_option_equal(a->returns, b->returns) && expr_option_equal(a->fails, b->fails) && expr_option_equal(a->available, b->available) && syntax_span_equal(a->span, b->span);
}
int tool_compare(const struct tool *a, const struct tool *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->consequence > b->consequence) - (a->consequence < b->consequence);
    if (!order) order = (a->additive > b->additive) - (a->additive < b->additive);
    if (!order) order = (a->idempotent > b->idempotent) - (a->idempotent < b->idempotent);
    if (!order) order = (a->closed > b->closed) - (a->closed < b->closed);
    if (!order) order = slice_compare(a->description, b->description);
    if (!order) order = slice_syntax_span_pair_compare(&a->action, &b->action);
    if (!order) order = expr_option_compare(a->returns, b->returns);
    if (!order) order = expr_option_compare(a->fails, b->fails);
    if (!order) order = expr_option_compare(a->available, b->available);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct binds binds_clone(const struct binds *x) {
    struct binds copy = *x;
    copy.names = slice_list_clone(copy.names);
    return copy;
}
bool binds_equal(const struct binds *a, const struct binds *b) {
    return slice_list_equal(a->names, b->names) && slice_option_equal(a->index, b->index);
}
int binds_compare(const struct binds *a, const struct binds *b) {
    int order = slice_list_compare(a->names, b->names);
    return order ? order : slice_option_compare(a->index, b->index);
}
struct ast_node_list_binds_pair ast_node_list_binds_pair_clone(const struct ast_node_list_binds_pair *x) {
    struct ast_node_list_binds_pair copy = *x;
    copy.first = ast_node_list_clone(copy.first);
    copy.second = binds_clone(&copy.second);
    return copy;
}
bool ast_node_list_binds_pair_equal(const struct ast_node_list_binds_pair *a, const struct ast_node_list_binds_pair *b) {
    return ast_node_list_equal(a->first, b->first) && binds_equal(&a->second, &b->second);
}
int ast_node_list_binds_pair_compare(const struct ast_node_list_binds_pair *a, const struct ast_node_list_binds_pair *b) {
    int order = ast_node_list_compare(a->first, b->first);
    return order ? order : binds_compare(&a->second, &b->second);
}
struct ast_node_list_binds_pair_x2 ast_node_list_binds_pair_x2_clone(const struct ast_node_list_binds_pair_x2 *x) {
    struct ast_node_list_binds_pair_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = ast_node_list_binds_pair_clone(&copy.at[i]);
    return copy;
}
bool ast_node_list_binds_pair_x2_equal(const struct ast_node_list_binds_pair_x2 *a, const struct ast_node_list_binds_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(ast_node_list_binds_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int ast_node_list_binds_pair_x2_compare(const struct ast_node_list_binds_pair_x2 *a, const struct ast_node_list_binds_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = ast_node_list_binds_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct scoped_child_lists scoped_child_lists_clone(const struct scoped_child_lists *x) {
    struct scoped_child_lists copy = *x;
    switch (copy.kind) {
    case SCOPED_CHILD_LISTS_FIXED:
        copy.fixed.items = ast_node_list_binds_pair_x2_clone(&copy.fixed.items);
        break;
    case SCOPED_CHILD_LISTS_ARMS:
        copy.arms = view_match_arm_list_clone(copy.arms);
        break;
    default:
        break;
    }
    return copy;
}
bool scoped_child_lists_equal(const struct scoped_child_lists *a, const struct scoped_child_lists *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCOPED_CHILD_LISTS_FIXED:
        return ast_node_list_binds_pair_x2_equal(&a->fixed.items, &b->fixed.items) && a->fixed.front == b->fixed.front && a->fixed.back == b->fixed.back;
    case SCOPED_CHILD_LISTS_ARMS:
        return view_match_arm_list_equal(a->arms, b->arms);
    default:
        return true;
    }
}
int scoped_child_lists_compare(const struct scoped_child_lists *a, const struct scoped_child_lists *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCOPED_CHILD_LISTS_FIXED: {
        int order = ast_node_list_binds_pair_x2_compare(&a->fixed.items, &b->fixed.items);
        if (!order) order = (a->fixed.front > b->fixed.front) - (a->fixed.front < b->fixed.front);
        return order ? order : (a->fixed.back > b->fixed.back) - (a->fixed.back < b->fixed.back);
    }
    case SCOPED_CHILD_LISTS_ARMS: {
        return view_match_arm_list_compare(a->arms, b->arms);
    }
    default:
        return 0;
    }
}
struct ast_node_list_mut_binds_pair ast_node_list_mut_binds_pair_clone(const struct ast_node_list_mut_binds_pair *x) {
    struct ast_node_list_mut_binds_pair copy = *x;
    copy.second = binds_clone(&copy.second);
    return copy;
}
bool ast_node_list_mut_binds_pair_equal(const struct ast_node_list_mut_binds_pair *a, const struct ast_node_list_mut_binds_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_node_list_equal((*a->first), (*b->first)))) && binds_equal(&a->second, &b->second);
}
int ast_node_list_mut_binds_pair_compare(const struct ast_node_list_mut_binds_pair *a, const struct ast_node_list_mut_binds_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_node_list_compare((*a->first), (*b->first)));
    return order ? order : binds_compare(&a->second, &b->second);
}
struct ast_node_list_mut_binds_pair_option ast_node_list_mut_binds_pair_option_clone(struct ast_node_list_mut_binds_pair_option x) {
    struct ast_node_list_mut_binds_pair_option copy = x;
    if (copy.some) copy.value = ast_node_list_mut_binds_pair_clone(&copy.value);
    return copy;
}
bool ast_node_list_mut_binds_pair_option_equal(struct ast_node_list_mut_binds_pair_option a, struct ast_node_list_mut_binds_pair_option b) {
    return a.some == b.some && (!a.some || ast_node_list_mut_binds_pair_equal(&a.value, &b.value));
}
int ast_node_list_mut_binds_pair_option_compare(struct ast_node_list_mut_binds_pair_option a, struct ast_node_list_mut_binds_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_list_mut_binds_pair_compare(&a.value, &b.value);
}
struct scoped_child_lists_mut scoped_child_lists_mut_clone(const struct scoped_child_lists_mut *x) {
    struct scoped_child_lists_mut copy = *x;
    switch (copy.kind) {
    case SCOPED_CHILD_LISTS_MUT_FIXED:
        copy.fixed.first = ast_node_list_mut_binds_pair_option_clone(copy.fixed.first);
        copy.fixed.second = ast_node_list_mut_binds_pair_option_clone(copy.fixed.second);
        break;
    case SCOPED_CHILD_LISTS_MUT_ARMS:
        copy.arms = view_match_arm_list_clone(copy.arms);
        break;
    default:
        break;
    }
    return copy;
}
bool scoped_child_lists_mut_equal(const struct scoped_child_lists_mut *a, const struct scoped_child_lists_mut *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCOPED_CHILD_LISTS_MUT_FIXED:
        return ast_node_list_mut_binds_pair_option_equal(a->fixed.first, b->fixed.first) && ast_node_list_mut_binds_pair_option_equal(a->fixed.second, b->fixed.second);
    case SCOPED_CHILD_LISTS_MUT_ARMS:
        return view_match_arm_list_equal(a->arms, b->arms);
    default:
        return true;
    }
}
int scoped_child_lists_mut_compare(const struct scoped_child_lists_mut *a, const struct scoped_child_lists_mut *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCOPED_CHILD_LISTS_MUT_FIXED: {
        int order = ast_node_list_mut_binds_pair_option_compare(a->fixed.first, b->fixed.first);
        return order ? order : ast_node_list_mut_binds_pair_option_compare(a->fixed.second, b->fixed.second);
    }
    case SCOPED_CHILD_LISTS_MUT_ARMS: {
        return view_match_arm_list_compare(a->arms, b->arms);
    }
    default:
        return 0;
    }
}
struct ast_node_list_binds_pair_list ast_node_list_binds_pair_list_clone(struct ast_node_list_binds_pair_list x) {
    struct ast_node_list_binds_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_node_list_binds_pair_clone(item);
    return copy;
}
bool ast_node_list_binds_pair_list_equal(struct ast_node_list_binds_pair_list a, struct ast_node_list_binds_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_list_binds_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_node_list_binds_pair_list_compare(struct ast_node_list_binds_pair_list a, struct ast_node_list_binds_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_list_binds_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct child_lists child_lists_clone(const struct child_lists *x) {
    struct child_lists copy = *x;
    copy.value = ast_node_list_binds_pair_list_clone(copy.value);
    return copy;
}
bool child_lists_equal(const struct child_lists *a, const struct child_lists *b) {
    return ast_node_list_binds_pair_list_equal(a->value, b->value);
}
int child_lists_compare(const struct child_lists *a, const struct child_lists *b) {
    return ast_node_list_binds_pair_list_compare(a->value, b->value);
}
struct ast_node_list_mut_binds_pair_list ast_node_list_mut_binds_pair_list_clone(struct ast_node_list_mut_binds_pair_list x) {
    struct ast_node_list_mut_binds_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_node_list_mut_binds_pair_clone(item);
    return copy;
}
bool ast_node_list_mut_binds_pair_list_equal(struct ast_node_list_mut_binds_pair_list a, struct ast_node_list_mut_binds_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_list_mut_binds_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_node_list_mut_binds_pair_list_compare(struct ast_node_list_mut_binds_pair_list a, struct ast_node_list_mut_binds_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_list_mut_binds_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct child_lists_mut child_lists_mut_clone(const struct child_lists_mut *x) {
    struct child_lists_mut copy = *x;
    copy.value = ast_node_list_mut_binds_pair_list_clone(copy.value);
    return copy;
}
bool child_lists_mut_equal(const struct child_lists_mut *a, const struct child_lists_mut *b) {
    return ast_node_list_mut_binds_pair_list_equal(a->value, b->value);
}
int child_lists_mut_compare(const struct child_lists_mut *a, const struct child_lists_mut *b) {
    return ast_node_list_mut_binds_pair_list_compare(a->value, b->value);
}
struct ast_node_list_list ast_node_list_list_clone(struct ast_node_list_list x) {
    struct ast_node_list_list copy = COPY(x);
    EACH (item, copy) *item = ast_node_list_clone((*item));
    return copy;
}
bool ast_node_list_list_equal(struct ast_node_list_list a, struct ast_node_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_node_list_list_compare(struct ast_node_list_list a, struct ast_node_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct walk_walk walk_walk_clone(const struct walk_walk *x) {
    struct walk_walk copy = *x;
    copy.stack = ast_node_list_list_clone(copy.stack);
    return copy;
}
bool walk_walk_equal(const struct walk_walk *a, const struct walk_walk *b) {
    return ast_node_list_list_equal(a->stack, b->stack);
}
int walk_walk_compare(const struct walk_walk *a, const struct walk_walk *b) {
    return ast_node_list_list_compare(a->stack, b->stack);
}
struct const_scalar_option const_scalar_option_clone(struct const_scalar_option x) {
    struct const_scalar_option copy = x;
    if (copy.some) copy.value = const_scalar_clone(&copy.value);
    return copy;
}
bool const_scalar_option_equal(struct const_scalar_option a, struct const_scalar_option b) {
    return a.some == b.some && (!a.some || const_scalar_equal(&a.value, &b.value));
}
int const_scalar_option_compare(struct const_scalar_option a, struct const_scalar_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return const_scalar_compare(&a.value, &b.value);
}
struct slice_const_scalar_pair_list slice_const_scalar_pair_list_clone(struct slice_const_scalar_pair_list x) {
    struct slice_const_scalar_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_const_scalar_pair_clone(item);
    return copy;
}
bool slice_const_scalar_pair_list_equal(struct slice_const_scalar_pair_list a, struct slice_const_scalar_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_const_scalar_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_const_scalar_pair_list_compare(struct slice_const_scalar_pair_list a, struct slice_const_scalar_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_const_scalar_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_const_scalar_pair slice_const_scalar_pair_clone(const struct slice_const_scalar_pair *x) {
    struct slice_const_scalar_pair copy = *x;
    copy.second = const_scalar_clone(&copy.second);
    return copy;
}
bool slice_const_scalar_pair_equal(const struct slice_const_scalar_pair *a, const struct slice_const_scalar_pair *b) {
    return slice_equal(a->first, b->first) && const_scalar_equal(&a->second, &b->second);
}
int slice_const_scalar_pair_compare(const struct slice_const_scalar_pair *a, const struct slice_const_scalar_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : const_scalar_compare(&a->second, &b->second);
}
struct syntax_span_slice_pair syntax_span_slice_pair_clone(const struct syntax_span_slice_pair *x) {
    return *x;
}
bool syntax_span_slice_pair_equal(const struct syntax_span_slice_pair *a, const struct syntax_span_slice_pair *b) {
    return syntax_span_equal(a->first, b->first) && slice_equal(a->second, b->second);
}
int syntax_span_slice_pair_compare(const struct syntax_span_slice_pair *a, const struct syntax_span_slice_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct syntax_span_syntax_span_pair syntax_span_syntax_span_pair_clone(const struct syntax_span_syntax_span_pair *x) {
    return *x;
}
bool syntax_span_syntax_span_pair_equal(const struct syntax_span_syntax_span_pair *a, const struct syntax_span_syntax_span_pair *b) {
    return syntax_span_equal(a->first, b->first) && syntax_span_equal(a->second, b->second);
}
int syntax_span_syntax_span_pair_compare(const struct syntax_span_syntax_span_pair *a, const struct syntax_span_syntax_span_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct slice_expr_syntax_span_triple slice_expr_syntax_span_triple_clone(const struct slice_expr_syntax_span_triple *x) {
    struct slice_expr_syntax_span_triple copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool slice_expr_syntax_span_triple_equal(const struct slice_expr_syntax_span_triple *a, const struct slice_expr_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && expr_equal(&a->second, &b->second) && syntax_span_equal(a->third, b->third);
}
int slice_expr_syntax_span_triple_compare(const struct slice_expr_syntax_span_triple *a, const struct slice_expr_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = expr_compare(&a->second, &b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct named_slot_list named_slot_list_clone(struct named_slot_list x) {
    struct named_slot_list copy = COPY(x);
    return copy;
}
bool named_slot_list_equal(struct named_slot_list a, struct named_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(named_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int named_slot_list_compare(struct named_slot_list a, struct named_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = named_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_list_pair syntax_span_syntax_span_list_pair_clone(const struct syntax_span_syntax_span_list_pair *x) {
    struct syntax_span_syntax_span_list_pair copy = *x;
    copy.second = syntax_span_list_clone(copy.second);
    return copy;
}
bool syntax_span_syntax_span_list_pair_equal(const struct syntax_span_syntax_span_list_pair *a, const struct syntax_span_syntax_span_list_pair *b) {
    return syntax_span_equal(a->first, b->first) && syntax_span_list_equal(a->second, b->second);
}
int syntax_span_syntax_span_list_pair_compare(const struct syntax_span_syntax_span_list_pair *a, const struct syntax_span_syntax_span_list_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : syntax_span_list_compare(a->second, b->second);
}
struct u32_stream_event_pair u32_stream_event_pair_clone(const struct u32_stream_event_pair *x) {
    return *x;
}
bool u32_stream_event_pair_equal(const struct u32_stream_event_pair *a, const struct u32_stream_event_pair *b) {
    return a->first == b->first && stream_event_equal(&a->second, &b->second);
}
int u32_stream_event_pair_compare(const struct u32_stream_event_pair *a, const struct u32_stream_event_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : stream_event_compare(&a->second, &b->second);
}
struct slice_bin_op_pair_list slice_bin_op_pair_list_clone(struct slice_bin_op_pair_list x) {
    struct slice_bin_op_pair_list copy = COPY(x);
    return copy;
}
bool slice_bin_op_pair_list_equal(struct slice_bin_op_pair_list a, struct slice_bin_op_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_bin_op_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_bin_op_pair_list_compare(struct slice_bin_op_pair_list a, struct slice_bin_op_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_bin_op_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bin_op_pair slice_bin_op_pair_clone(struct slice_bin_op_pair x) {
    return x;
}
bool slice_bin_op_pair_equal(struct slice_bin_op_pair a, struct slice_bin_op_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_bin_op_pair_compare(struct slice_bin_op_pair a, struct slice_bin_op_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct ast_binding_ref_expr_pair_list ast_binding_ref_expr_pair_list_clone(struct ast_binding_ref_expr_pair_list x) {
    struct ast_binding_ref_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_binding_ref_expr_pair_clone(item);
    return copy;
}
bool ast_binding_ref_expr_pair_list_equal(struct ast_binding_ref_expr_pair_list a, struct ast_binding_ref_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_binding_ref_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_binding_ref_expr_pair_list_compare(struct ast_binding_ref_expr_pair_list a, struct ast_binding_ref_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_binding_ref_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_binding_ref_expr_pair ast_binding_ref_expr_pair_clone(const struct ast_binding_ref_expr_pair *x) {
    struct ast_binding_ref_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool ast_binding_ref_expr_pair_equal(const struct ast_binding_ref_expr_pair *a, const struct ast_binding_ref_expr_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_binding_equal(a->first, b->first))) && expr_equal(&a->second, &b->second);
}
int ast_binding_ref_expr_pair_compare(const struct ast_binding_ref_expr_pair *a, const struct ast_binding_ref_expr_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_binding_compare(a->first, b->first));
    return order ? order : expr_compare(&a->second, &b->second);
}
struct ast_binding_inline_owner_u32_triple ast_binding_inline_owner_u32_triple_clone(const struct ast_binding_inline_owner_u32_triple *x) {
    struct ast_binding_inline_owner_u32_triple copy = *x;
    copy.first = ast_binding_clone(&copy.first);
    return copy;
}
bool ast_binding_inline_owner_u32_triple_equal(const struct ast_binding_inline_owner_u32_triple *a, const struct ast_binding_inline_owner_u32_triple *b) {
    return ast_binding_equal(&a->first, &b->first) && inline_owner_equal(a->second, b->second) && a->third == b->third;
}
int ast_binding_inline_owner_u32_triple_compare(const struct ast_binding_inline_owner_u32_triple *a, const struct ast_binding_inline_owner_u32_triple *b) {
    int order = ast_binding_compare(&a->first, &b->first);
    if (!order) order = inline_owner_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct ast_action_u32_pair ast_action_u32_pair_clone(const struct ast_action_u32_pair *x) {
    struct ast_action_u32_pair copy = *x;
    copy.first = ast_action_clone(&copy.first);
    return copy;
}
bool ast_action_u32_pair_equal(const struct ast_action_u32_pair *a, const struct ast_action_u32_pair *b) {
    return ast_action_equal(&a->first, &b->first) && a->second == b->second;
}
int ast_action_u32_pair_compare(const struct ast_action_u32_pair *a, const struct ast_action_u32_pair *b) {
    int order = ast_action_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct expr_inline_owner_pair expr_inline_owner_pair_clone(const struct expr_inline_owner_pair *x) {
    struct expr_inline_owner_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    return copy;
}
bool expr_inline_owner_pair_equal(const struct expr_inline_owner_pair *a, const struct expr_inline_owner_pair *b) {
    return expr_equal(&a->first, &b->first) && inline_owner_equal(a->second, b->second);
}
int expr_inline_owner_pair_compare(const struct expr_inline_owner_pair *a, const struct expr_inline_owner_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : inline_owner_compare(a->second, b->second);
}
struct inline_owner_u32_pair inline_owner_u32_pair_clone(struct inline_owner_u32_pair x) {
    return x;
}
bool inline_owner_u32_pair_equal(struct inline_owner_u32_pair a, struct inline_owner_u32_pair b) {
    return inline_owner_equal(a.first, b.first) && a.second == b.second;
}
int inline_owner_u32_pair_compare(struct inline_owner_u32_pair a, struct inline_owner_u32_pair b) {
    int order = inline_owner_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct inline_owner_slice_pair inline_owner_slice_pair_clone(struct inline_owner_slice_pair x) {
    return x;
}
bool inline_owner_slice_pair_equal(struct inline_owner_slice_pair a, struct inline_owner_slice_pair b) {
    return inline_owner_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int inline_owner_slice_pair_compare(struct inline_owner_slice_pair a, struct inline_owner_slice_pair b) {
    int order = inline_owner_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct u32_syntax_span_pair u32_syntax_span_pair_clone(struct u32_syntax_span_pair x) {
    return x;
}
bool u32_syntax_span_pair_equal(struct u32_syntax_span_pair a, struct u32_syntax_span_pair b) {
    return a.first == b.first && syntax_span_equal(a.second, b.second);
}
int u32_syntax_span_pair_compare(struct u32_syntax_span_pair a, struct u32_syntax_span_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : syntax_span_compare(a.second, b.second);
}
struct stmt_ref_list stmt_ref_list_clone(struct stmt_ref_list x) {
    struct stmt_ref_list copy = COPY(x);
    return copy;
}
bool stmt_ref_list_equal(struct stmt_ref_list a, struct stmt_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && stmt_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int stmt_ref_list_compare(struct stmt_ref_list a, struct stmt_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : stmt_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_expr_list_pair expr_ref_expr_list_pair_clone(const struct expr_ref_expr_list_pair *x) {
    struct expr_ref_expr_list_pair copy = *x;
    copy.second = expr_list_clone(copy.second);
    return copy;
}
bool expr_ref_expr_list_pair_equal(const struct expr_ref_expr_list_pair *a, const struct expr_ref_expr_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && expr_list_equal(a->second, b->second);
}
int expr_ref_expr_list_pair_compare(const struct expr_ref_expr_list_pair *a, const struct expr_ref_expr_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : expr_list_compare(a->second, b->second);
}
struct expr_ref_expr_list_pair_option expr_ref_expr_list_pair_option_clone(struct expr_ref_expr_list_pair_option x) {
    struct expr_ref_expr_list_pair_option copy = x;
    if (copy.some) copy.value = expr_ref_expr_list_pair_clone(&copy.value);
    return copy;
}
bool expr_ref_expr_list_pair_option_equal(struct expr_ref_expr_list_pair_option a, struct expr_ref_expr_list_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_expr_list_pair_equal(&a.value, &b.value));
}
int expr_ref_expr_list_pair_option_compare(struct expr_ref_expr_list_pair_option a, struct expr_ref_expr_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_expr_list_pair_compare(&a.value, &b.value);
}
struct stmt_option stmt_option_clone(struct stmt_option x) {
    struct stmt_option copy = x;
    if (copy.some) copy.value = stmt_clone(&copy.value);
    return copy;
}
bool stmt_option_equal(struct stmt_option a, struct stmt_option b) {
    return a.some == b.some && (!a.some || stmt_equal(&a.value, &b.value));
}
int stmt_option_compare(struct stmt_option a, struct stmt_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stmt_compare(&a.value, &b.value);
}
struct ambiguous_list ambiguous_list_clone(struct ambiguous_list x) {
    struct ambiguous_list copy = COPY(x);
    return copy;
}
bool ambiguous_list_equal(struct ambiguous_list a, struct ambiguous_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ambiguous_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ambiguous_list_compare(struct ambiguous_list a, struct ambiguous_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ambiguous_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_syntax_error_list_pair ast_file_syntax_error_list_pair_clone(const struct ast_file_syntax_error_list_pair *x) {
    struct ast_file_syntax_error_list_pair copy = *x;
    copy.first = ast_file_clone(&copy.first);
    copy.second = syntax_error_list_clone(copy.second);
    return copy;
}
bool ast_file_syntax_error_list_pair_equal(const struct ast_file_syntax_error_list_pair *a, const struct ast_file_syntax_error_list_pair *b) {
    return ast_file_equal(&a->first, &b->first) && syntax_error_list_equal(a->second, b->second);
}
int ast_file_syntax_error_list_pair_compare(const struct ast_file_syntax_error_list_pair *a, const struct ast_file_syntax_error_list_pair *b) {
    int order = ast_file_compare(&a->first, &b->first);
    return order ? order : syntax_error_list_compare(a->second, b->second);
}
struct expanded_syntax_error_list_pair expanded_syntax_error_list_pair_clone(const struct expanded_syntax_error_list_pair *x) {
    struct expanded_syntax_error_list_pair copy = *x;
    copy.first = expanded_clone(&copy.first);
    copy.second = syntax_error_list_clone(copy.second);
    return copy;
}
bool expanded_syntax_error_list_pair_equal(const struct expanded_syntax_error_list_pair *a, const struct expanded_syntax_error_list_pair *b) {
    return expanded_equal(&a->first, &b->first) && syntax_error_list_equal(a->second, b->second);
}
int expanded_syntax_error_list_pair_compare(const struct expanded_syntax_error_list_pair *a, const struct expanded_syntax_error_list_pair *b) {
    int order = expanded_compare(&a->first, &b->first);
    return order ? order : syntax_error_list_compare(a->second, b->second);
}
struct bool_arms_expansion_pair bool_arms_expansion_pair_clone(struct bool_arms_expansion_pair x) {
    return x;
}
bool bool_arms_expansion_pair_equal(struct bool_arms_expansion_pair a, struct bool_arms_expansion_pair b) {
    return a.first == b.first && arms_expansion_equal(a.second, b.second);
}
int bool_arms_expansion_pair_compare(struct bool_arms_expansion_pair a, struct bool_arms_expansion_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : arms_expansion_compare(a.second, b.second);
}
struct syntax_span_syntax_span_pair_option syntax_span_syntax_span_pair_option_clone(struct syntax_span_syntax_span_pair_option x) {
    return x;
}
bool syntax_span_syntax_span_pair_option_equal(struct syntax_span_syntax_span_pair_option a, struct syntax_span_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || syntax_span_syntax_span_pair_equal(&a.value, &b.value));
}
int syntax_span_syntax_span_pair_option_compare(struct syntax_span_syntax_span_pair_option a, struct syntax_span_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_syntax_span_pair_compare(&a.value, &b.value);
}
struct syntax_span_u32_pair_list syntax_span_u32_pair_list_clone(struct syntax_span_u32_pair_list x) {
    struct syntax_span_u32_pair_list copy = COPY(x);
    return copy;
}
bool syntax_span_u32_pair_list_equal(struct syntax_span_u32_pair_list a, struct syntax_span_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_span_u32_pair_list_compare(struct syntax_span_u32_pair_list a, struct syntax_span_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_u32_pair syntax_span_u32_pair_clone(struct syntax_span_u32_pair x) {
    return x;
}
bool syntax_span_u32_pair_equal(struct syntax_span_u32_pair a, struct syntax_span_u32_pair b) {
    return syntax_span_equal(a.first, b.first) && a.second == b.second;
}
int syntax_span_u32_pair_compare(struct syntax_span_u32_pair a, struct syntax_span_u32_pair b) {
    int order = syntax_span_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct syntax_span_x2 syntax_span_x2_clone(const struct syntax_span_x2 *x) {
    return *x;
}
bool syntax_span_x2_equal(const struct syntax_span_x2 *a, const struct syntax_span_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(syntax_span_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int syntax_span_x2_compare(const struct syntax_span_x2 *a, const struct syntax_span_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = syntax_span_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct syntax_span_x2_x2 syntax_span_x2_x2_clone(const struct syntax_span_x2_x2 *x) {
    return *x;
}
bool syntax_span_x2_x2_equal(const struct syntax_span_x2_x2 *a, const struct syntax_span_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(syntax_span_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int syntax_span_x2_x2_compare(const struct syntax_span_x2_x2 *a, const struct syntax_span_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = syntax_span_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_syntax_span_slice_pair_result slice_syntax_span_slice_pair_result_clone(const struct slice_syntax_span_slice_pair_result *x) {
    return *x;
}
bool slice_syntax_span_slice_pair_result_equal(const struct slice_syntax_span_slice_pair_result *a, const struct slice_syntax_span_slice_pair_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? slice_equal(a->value, b->value) : syntax_span_slice_pair_equal(&a->error, &b->error);
}
int slice_syntax_span_slice_pair_result_compare(const struct slice_syntax_span_slice_pair_result *a, const struct slice_syntax_span_slice_pair_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? slice_compare(a->value, b->value) : syntax_span_slice_pair_compare(&a->error, &b->error);
}
struct u32_u16_pair_syntax_span_map u32_u16_pair_syntax_span_map_clone(struct u32_u16_pair_syntax_span_map x) {
    struct u32_u16_pair_syntax_span_map copy = COPY(x);
    return copy;
}
bool u32_u16_pair_syntax_span_map_equal(struct u32_u16_pair_syntax_span_map a, struct u32_u16_pair_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u16_pair_equal(a.at[i].key, b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u16_pair_syntax_span_map_compare(struct u32_u16_pair_syntax_span_map a, struct u32_u16_pair_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u16_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_syntax_span_map u32_u32_pair_syntax_span_map_clone(struct u32_u32_pair_syntax_span_map x) {
    struct u32_u32_pair_syntax_span_map copy = COPY(x);
    return copy;
}
bool u32_u32_pair_syntax_span_map_equal(struct u32_u32_pair_syntax_span_map a, struct u32_u32_pair_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_pair_syntax_span_map_compare(struct u32_u32_pair_syntax_span_map a, struct u32_u32_pair_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_pair_syntax_span_syntax_span_list_pair_map u32_size_pair_syntax_span_syntax_span_list_pair_map_clone(struct u32_size_pair_syntax_span_syntax_span_list_pair_map x) {
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_syntax_span_list_pair_clone(&item->value);
    }
    return copy;
}
bool u32_size_pair_syntax_span_syntax_span_list_pair_map_equal(struct u32_size_pair_syntax_span_syntax_span_list_pair_map a, struct u32_size_pair_syntax_span_syntax_span_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_size_pair_equal(a.at[i].key, b.at[i].key) && syntax_span_syntax_span_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_size_pair_syntax_span_syntax_span_list_pair_map_compare(struct u32_size_pair_syntax_span_syntax_span_list_pair_map a, struct u32_size_pair_syntax_span_syntax_span_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_syntax_span_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_pair_list syntax_span_slice_pair_list_clone(struct syntax_span_slice_pair_list x) {
    struct syntax_span_slice_pair_list copy = COPY(x);
    return copy;
}
bool syntax_span_slice_pair_list_equal(struct syntax_span_slice_pair_list a, struct syntax_span_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_slice_pair_list_compare(struct syntax_span_slice_pair_list a, struct syntax_span_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_set_map slice_syntax_span_set_map_clone(struct slice_syntax_span_set_map x) {
    struct slice_syntax_span_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_set_clone(item->value);
    }
    return copy;
}
bool slice_syntax_span_set_map_equal(struct slice_syntax_span_set_map a, struct slice_syntax_span_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_set_map_compare(struct slice_syntax_span_set_map a, struct slice_syntax_span_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_option_pair syntax_span_slice_option_pair_clone(const struct syntax_span_slice_option_pair *x) {
    return *x;
}
bool syntax_span_slice_option_pair_equal(const struct syntax_span_slice_option_pair *a, const struct syntax_span_slice_option_pair *b) {
    return syntax_span_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int syntax_span_slice_option_pair_compare(const struct syntax_span_slice_option_pair *a, const struct syntax_span_slice_option_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct syntax_span_slice_option_pair_option syntax_span_slice_option_pair_option_clone(struct syntax_span_slice_option_pair_option x) {
    return x;
}
bool syntax_span_slice_option_pair_option_equal(struct syntax_span_slice_option_pair_option a, struct syntax_span_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || syntax_span_slice_option_pair_equal(&a.value, &b.value));
}
int syntax_span_slice_option_pair_option_compare(struct syntax_span_slice_option_pair_option a, struct syntax_span_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_slice_option_pair_compare(&a.value, &b.value);
}
struct syntax_span_set_option syntax_span_set_option_clone(struct syntax_span_set_option x) {
    struct syntax_span_set_option copy = x;
    if (copy.some) copy.value = syntax_span_set_clone(copy.value);
    return copy;
}
bool syntax_span_set_option_equal(struct syntax_span_set_option a, struct syntax_span_set_option b) {
    return a.some == b.some && (!a.some || syntax_span_set_equal(a.value, b.value));
}
int syntax_span_set_option_compare(struct syntax_span_set_option a, struct syntax_span_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_set_compare(a.value, b.value);
}
struct u32_size_pair_syntax_span_map u32_size_pair_syntax_span_map_clone(struct u32_size_pair_syntax_span_map x) {
    struct u32_size_pair_syntax_span_map copy = COPY(x);
    return copy;
}
bool u32_size_pair_syntax_span_map_equal(struct u32_size_pair_syntax_span_map a, struct u32_size_pair_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_size_pair_equal(a.at[i].key, b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_size_pair_syntax_span_map_compare(struct u32_size_pair_syntax_span_map a, struct u32_size_pair_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_pair_syntax_span_map_option u32_size_pair_syntax_span_map_option_clone(struct u32_size_pair_syntax_span_map_option x) {
    struct u32_size_pair_syntax_span_map_option copy = x;
    if (copy.some) copy.value = u32_size_pair_syntax_span_map_clone(copy.value);
    return copy;
}
bool u32_size_pair_syntax_span_map_option_equal(struct u32_size_pair_syntax_span_map_option a, struct u32_size_pair_syntax_span_map_option b) {
    return a.some == b.some && (!a.some || u32_size_pair_syntax_span_map_equal(a.value, b.value));
}
int u32_size_pair_syntax_span_map_option_compare(struct u32_size_pair_syntax_span_map_option a, struct u32_size_pair_syntax_span_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_size_pair_syntax_span_map_compare(a.value, b.value);
}
struct u64_syntax_span_pair_list u64_syntax_span_pair_list_clone(struct u64_syntax_span_pair_list x) {
    struct u64_syntax_span_pair_list copy = COPY(x);
    return copy;
}
bool u64_syntax_span_pair_list_equal(struct u64_syntax_span_pair_list a, struct u64_syntax_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_syntax_span_pair_list_compare(struct u64_syntax_span_pair_list a, struct u64_syntax_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_syntax_span_pair u64_syntax_span_pair_clone(const struct u64_syntax_span_pair *x) {
    return *x;
}
bool u64_syntax_span_pair_equal(const struct u64_syntax_span_pair *a, const struct u64_syntax_span_pair *b) {
    return a->first == b->first && syntax_span_equal(a->second, b->second);
}
int u64_syntax_span_pair_compare(const struct u64_syntax_span_pair *a, const struct u64_syntax_span_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct expr_option_option expr_option_option_clone(struct expr_option_option x) {
    struct expr_option_option copy = x;
    if (copy.some) copy.value = expr_option_clone(copy.value);
    return copy;
}
bool expr_option_option_equal(struct expr_option_option a, struct expr_option_option b) {
    return a.some == b.some && (!a.some || expr_option_equal(a.value, b.value));
}
int expr_option_option_compare(struct expr_option_option a, struct expr_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_option_compare(a.value, b.value);
}
struct ast_action_list_option ast_action_list_option_clone(struct ast_action_list_option x) {
    struct ast_action_list_option copy = x;
    if (copy.some) copy.value = ast_action_list_clone(copy.value);
    return copy;
}
bool ast_action_list_option_equal(struct ast_action_list_option a, struct ast_action_list_option b) {
    return a.some == b.some && (!a.some || ast_action_list_equal(a.value, b.value));
}
int ast_action_list_option_compare(struct ast_action_list_option a, struct ast_action_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_action_list_compare(a.value, b.value);
}
struct expr_ref_list expr_ref_list_clone(struct expr_ref_list x) {
    struct expr_ref_list copy = COPY(x);
    return copy;
}
bool expr_ref_list_equal(struct expr_ref_list a, struct expr_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && expr_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int expr_ref_list_compare(struct expr_ref_list a, struct expr_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : expr_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_guard_decl_ref_list route_guard_decl_ref_list_clone(struct route_guard_decl_ref_list x) {
    struct route_guard_decl_ref_list copy = COPY(x);
    return copy;
}
bool route_guard_decl_ref_list_equal(struct route_guard_decl_ref_list a, struct route_guard_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && route_guard_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int route_guard_decl_ref_list_compare(struct route_guard_decl_ref_list a, struct route_guard_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : route_guard_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_list_option ast_node_list_option_clone(struct ast_node_list_option x) {
    struct ast_node_list_option copy = x;
    if (copy.some) copy.value = ast_node_list_clone(copy.value);
    return copy;
}
bool ast_node_list_option_equal(struct ast_node_list_option a, struct ast_node_list_option b) {
    return a.some == b.some && (!a.some || ast_node_list_equal(a.value, b.value));
}
int ast_node_list_option_compare(struct ast_node_list_option a, struct ast_node_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_list_compare(a.value, b.value);
}
struct syntax_ast_param_expr_slice_triple_list syntax_ast_param_expr_slice_triple_list_clone(struct syntax_ast_param_expr_slice_triple_list x) {
    struct syntax_ast_param_expr_slice_triple_list copy = COPY(x);
    EACH (item, copy) *item = syntax_ast_param_expr_slice_triple_clone(item);
    return copy;
}
bool syntax_ast_param_expr_slice_triple_list_equal(struct syntax_ast_param_expr_slice_triple_list a, struct syntax_ast_param_expr_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_ast_param_expr_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_ast_param_expr_slice_triple_list_compare(struct syntax_ast_param_expr_slice_triple_list a, struct syntax_ast_param_expr_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_ast_param_expr_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_ast_param_expr_slice_triple syntax_ast_param_expr_slice_triple_clone(const struct syntax_ast_param_expr_slice_triple *x) {
    struct syntax_ast_param_expr_slice_triple copy = *x;
    copy.first = syntax_ast_param_clone(&copy.first);
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool syntax_ast_param_expr_slice_triple_equal(const struct syntax_ast_param_expr_slice_triple *a, const struct syntax_ast_param_expr_slice_triple *b) {
    return syntax_ast_param_equal(&a->first, &b->first) && expr_equal(&a->second, &b->second) && slice_equal(a->third, b->third);
}
int syntax_ast_param_expr_slice_triple_compare(const struct syntax_ast_param_expr_slice_triple *a, const struct syntax_ast_param_expr_slice_triple *b) {
    int order = syntax_ast_param_compare(&a->first, &b->first);
    if (!order) order = expr_compare(&a->second, &b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct stmt_expr_ref_expr_ref_triple stmt_expr_ref_expr_ref_triple_clone(const struct stmt_expr_ref_expr_ref_triple *x) {
    struct stmt_expr_ref_expr_ref_triple copy = *x;
    copy.first = stmt_clone(&copy.first);
    return copy;
}
bool stmt_expr_ref_expr_ref_triple_equal(const struct stmt_expr_ref_expr_ref_triple *a, const struct stmt_expr_ref_expr_ref_triple *b) {
    return stmt_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && expr_equal(a->second, b->second))) && (a->third == b->third || (a->third && b->third && expr_equal(a->third, b->third)));
}
int stmt_expr_ref_expr_ref_triple_compare(const struct stmt_expr_ref_expr_ref_triple *a, const struct stmt_expr_ref_expr_ref_triple *b) {
    int order = stmt_compare(&a->first, &b->first);
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : expr_compare(a->second, b->second));
    return order ? order : (!a->third || !b->third ? !!a->third - !!b->third : expr_compare(a->third, b->third));
}
struct stmt_expr_ref_expr_ref_triple_option stmt_expr_ref_expr_ref_triple_option_clone(struct stmt_expr_ref_expr_ref_triple_option x) {
    struct stmt_expr_ref_expr_ref_triple_option copy = x;
    if (copy.some) copy.value = stmt_expr_ref_expr_ref_triple_clone(&copy.value);
    return copy;
}
bool stmt_expr_ref_expr_ref_triple_option_equal(struct stmt_expr_ref_expr_ref_triple_option a, struct stmt_expr_ref_expr_ref_triple_option b) {
    return a.some == b.some && (!a.some || stmt_expr_ref_expr_ref_triple_equal(&a.value, &b.value));
}
int stmt_expr_ref_expr_ref_triple_option_compare(struct stmt_expr_ref_expr_ref_triple_option a, struct stmt_expr_ref_expr_ref_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stmt_expr_ref_expr_ref_triple_compare(&a.value, &b.value);
}
struct expr_list_resource_pages_option_pair expr_list_resource_pages_option_pair_clone(const struct expr_list_resource_pages_option_pair *x) {
    struct expr_list_resource_pages_option_pair copy = *x;
    copy.first = expr_list_clone(copy.first);
    copy.second = resource_pages_option_clone(copy.second);
    return copy;
}
bool expr_list_resource_pages_option_pair_equal(const struct expr_list_resource_pages_option_pair *a, const struct expr_list_resource_pages_option_pair *b) {
    return expr_list_equal(a->first, b->first) && resource_pages_option_equal(a->second, b->second);
}
int expr_list_resource_pages_option_pair_compare(const struct expr_list_resource_pages_option_pair *a, const struct expr_list_resource_pages_option_pair *b) {
    int order = expr_list_compare(a->first, b->first);
    return order ? order : resource_pages_option_compare(a->second, b->second);
}
struct match_pattern_size_pair match_pattern_size_pair_clone(const struct match_pattern_size_pair *x) {
    struct match_pattern_size_pair copy = *x;
    copy.first = match_pattern_clone(&copy.first);
    return copy;
}
bool match_pattern_size_pair_equal(const struct match_pattern_size_pair *a, const struct match_pattern_size_pair *b) {
    return match_pattern_equal(&a->first, &b->first) && a->second == b->second;
}
int match_pattern_size_pair_compare(const struct match_pattern_size_pair *a, const struct match_pattern_size_pair *b) {
    int order = match_pattern_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct shared_reads_reader_list shared_reads_reader_list_clone(struct shared_reads_reader_list x) {
    struct shared_reads_reader_list copy = COPY(x);
    return copy;
}
bool shared_reads_reader_list_equal(struct shared_reads_reader_list a, struct shared_reads_reader_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shared_reads_reader_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int shared_reads_reader_list_compare(struct shared_reads_reader_list a, struct shared_reads_reader_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shared_reads_reader_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_list_slice_ast_node_list_map_pair ast_node_list_slice_ast_node_list_map_pair_clone(const struct ast_node_list_slice_ast_node_list_map_pair *x) {
    struct ast_node_list_slice_ast_node_list_map_pair copy = *x;
    copy.first = ast_node_list_clone(copy.first);
    copy.second = slice_ast_node_list_map_clone(copy.second);
    return copy;
}
bool ast_node_list_slice_ast_node_list_map_pair_equal(const struct ast_node_list_slice_ast_node_list_map_pair *a, const struct ast_node_list_slice_ast_node_list_map_pair *b) {
    return ast_node_list_equal(a->first, b->first) && slice_ast_node_list_map_equal(a->second, b->second);
}
int ast_node_list_slice_ast_node_list_map_pair_compare(const struct ast_node_list_slice_ast_node_list_map_pair *a, const struct ast_node_list_slice_ast_node_list_map_pair *b) {
    int order = ast_node_list_compare(a->first, b->first);
    return order ? order : slice_ast_node_list_map_compare(a->second, b->second);
}
struct use_node_prepared_option use_node_prepared_option_clone(struct use_node_prepared_option x) {
    struct use_node_prepared_option copy = x;
    if (copy.some) copy.value = use_node_prepared_clone(&copy.value);
    return copy;
}
bool use_node_prepared_option_equal(struct use_node_prepared_option a, struct use_node_prepared_option b) {
    return a.some == b.some && (!a.some || use_node_prepared_equal(&a.value, &b.value));
}
int use_node_prepared_option_compare(struct use_node_prepared_option a, struct use_node_prepared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return use_node_prepared_compare(&a.value, &b.value);
}
struct slice_instance_list_map_syntax_error_list_pair slice_instance_list_map_syntax_error_list_pair_clone(const struct slice_instance_list_map_syntax_error_list_pair *x) {
    struct slice_instance_list_map_syntax_error_list_pair copy = *x;
    copy.first = slice_instance_list_map_clone(copy.first);
    copy.second = syntax_error_list_clone(copy.second);
    return copy;
}
bool slice_instance_list_map_syntax_error_list_pair_equal(const struct slice_instance_list_map_syntax_error_list_pair *a, const struct slice_instance_list_map_syntax_error_list_pair *b) {
    return slice_instance_list_map_equal(a->first, b->first) && syntax_error_list_equal(a->second, b->second);
}
int slice_instance_list_map_syntax_error_list_pair_compare(const struct slice_instance_list_map_syntax_error_list_pair *a, const struct slice_instance_list_map_syntax_error_list_pair *b) {
    int order = slice_instance_list_map_compare(a->first, b->first);
    return order ? order : syntax_error_list_compare(a->second, b->second);
}
struct expanded_ast_component_list_syntax_error_list_triple expanded_ast_component_list_syntax_error_list_triple_clone(const struct expanded_ast_component_list_syntax_error_list_triple *x) {
    struct expanded_ast_component_list_syntax_error_list_triple copy = *x;
    copy.first = expanded_clone(&copy.first);
    copy.second = ast_component_list_clone(copy.second);
    copy.third = syntax_error_list_clone(copy.third);
    return copy;
}
bool expanded_ast_component_list_syntax_error_list_triple_equal(const struct expanded_ast_component_list_syntax_error_list_triple *a, const struct expanded_ast_component_list_syntax_error_list_triple *b) {
    return expanded_equal(&a->first, &b->first) && ast_component_list_equal(a->second, b->second) && syntax_error_list_equal(a->third, b->third);
}
int expanded_ast_component_list_syntax_error_list_triple_compare(const struct expanded_ast_component_list_syntax_error_list_triple *a, const struct expanded_ast_component_list_syntax_error_list_triple *b) {
    int order = expanded_compare(&a->first, &b->first);
    if (!order) order = ast_component_list_compare(a->second, b->second);
    return order ? order : syntax_error_list_compare(a->third, b->third);
}
struct slice_ast_component_ref_map slice_ast_component_ref_map_clone(struct slice_ast_component_ref_map x) {
    struct slice_ast_component_ref_map copy = COPY(x);
    return copy;
}
bool slice_ast_component_ref_map_equal(struct slice_ast_component_ref_map a, struct slice_ast_component_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && ast_component_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_ast_component_ref_map_compare(struct slice_ast_component_ref_map a, struct slice_ast_component_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : ast_component_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expanded_syntax_error_list_syntax_span_set_option_triple expanded_syntax_error_list_syntax_span_set_option_triple_clone(const struct expanded_syntax_error_list_syntax_span_set_option_triple *x) {
    struct expanded_syntax_error_list_syntax_span_set_option_triple copy = *x;
    copy.first = expanded_clone(&copy.first);
    copy.second = syntax_error_list_clone(copy.second);
    copy.third = syntax_span_set_option_clone(copy.third);
    return copy;
}
bool expanded_syntax_error_list_syntax_span_set_option_triple_equal(const struct expanded_syntax_error_list_syntax_span_set_option_triple *a, const struct expanded_syntax_error_list_syntax_span_set_option_triple *b) {
    return expanded_equal(&a->first, &b->first) && syntax_error_list_equal(a->second, b->second) && syntax_span_set_option_equal(a->third, b->third);
}
int expanded_syntax_error_list_syntax_span_set_option_triple_compare(const struct expanded_syntax_error_list_syntax_span_set_option_triple *a, const struct expanded_syntax_error_list_syntax_span_set_option_triple *b) {
    int order = expanded_compare(&a->first, &b->first);
    if (!order) order = syntax_error_list_compare(a->second, b->second);
    return order ? order : syntax_span_set_option_compare(a->third, b->third);
}
struct slice_syntax_ast_param_ref_list_map slice_syntax_ast_param_ref_list_map_clone(struct slice_syntax_ast_param_ref_list_map x) {
    struct slice_syntax_ast_param_ref_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_ast_param_ref_list_clone(item->value);
    }
    return copy;
}
bool slice_syntax_ast_param_ref_list_map_equal(struct slice_syntax_ast_param_ref_list_map a, struct slice_syntax_ast_param_ref_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_ast_param_ref_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_ast_param_ref_list_map_compare(struct slice_syntax_ast_param_ref_list_map a, struct slice_syntax_ast_param_ref_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_ast_param_ref_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_ast_param_ref_list syntax_ast_param_ref_list_clone(struct syntax_ast_param_ref_list x) {
    struct syntax_ast_param_ref_list copy = COPY(x);
    return copy;
}
bool syntax_ast_param_ref_list_equal(struct syntax_ast_param_ref_list a, struct syntax_ast_param_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && syntax_ast_param_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int syntax_ast_param_ref_list_compare(struct syntax_ast_param_ref_list a, struct syntax_ast_param_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : syntax_ast_param_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_expr_list_syntax_span_triple_map slice_slice_expr_list_syntax_span_triple_map_clone(struct slice_slice_expr_list_syntax_span_triple_map x) {
    struct slice_slice_expr_list_syntax_span_triple_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_expr_list_syntax_span_triple_clone(&item->value);
    }
    return copy;
}
bool slice_slice_expr_list_syntax_span_triple_map_equal(struct slice_slice_expr_list_syntax_span_triple_map a, struct slice_slice_expr_list_syntax_span_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_expr_list_syntax_span_triple_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_expr_list_syntax_span_triple_map_compare(struct slice_slice_expr_list_syntax_span_triple_map a, struct slice_slice_expr_list_syntax_span_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_expr_list_syntax_span_triple_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_list_syntax_span_triple slice_expr_list_syntax_span_triple_clone(const struct slice_expr_list_syntax_span_triple *x) {
    struct slice_expr_list_syntax_span_triple copy = *x;
    copy.second = expr_list_clone(copy.second);
    return copy;
}
bool slice_expr_list_syntax_span_triple_equal(const struct slice_expr_list_syntax_span_triple *a, const struct slice_expr_list_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && expr_list_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int slice_expr_list_syntax_span_triple_compare(const struct slice_expr_list_syntax_span_triple *a, const struct slice_expr_list_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = expr_list_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct raw_token_list raw_token_list_clone(struct raw_token_list x) {
    struct raw_token_list copy = COPY(x);
    return copy;
}
bool raw_token_list_equal(struct raw_token_list a, struct raw_token_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(raw_token_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int raw_token_list_compare(struct raw_token_list a, struct raw_token_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = raw_token_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct delim_list delim_list_clone(struct delim_list x) {
    struct delim_list copy = COPY(x);
    return copy;
}
bool delim_list_equal(struct delim_list a, struct delim_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int delim_list_compare(struct delim_list a, struct delim_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bool_syntax_span_triple_list slice_bool_syntax_span_triple_list_clone(struct slice_bool_syntax_span_triple_list x) {
    struct slice_bool_syntax_span_triple_list copy = COPY(x);
    return copy;
}
bool slice_bool_syntax_span_triple_list_equal(struct slice_bool_syntax_span_triple_list a, struct slice_bool_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_bool_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_bool_syntax_span_triple_list_compare(struct slice_bool_syntax_span_triple_list a, struct slice_bool_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_bool_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_bool_syntax_span_triple slice_bool_syntax_span_triple_clone(const struct slice_bool_syntax_span_triple *x) {
    return *x;
}
bool slice_bool_syntax_span_triple_equal(const struct slice_bool_syntax_span_triple *a, const struct slice_bool_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && a->second == b->second && syntax_span_equal(a->third, b->third);
}
int slice_bool_syntax_span_triple_compare(const struct slice_bool_syntax_span_triple *a, const struct slice_bool_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_slice_type_expr_triple slice_slice_type_expr_triple_clone(const struct slice_slice_type_expr_triple *x) {
    struct slice_slice_type_expr_triple copy = *x;
    copy.third = type_expr_clone(&copy.third);
    return copy;
}
bool slice_slice_type_expr_triple_equal(const struct slice_slice_type_expr_triple *a, const struct slice_slice_type_expr_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && type_expr_equal(&a->third, &b->third);
}
int slice_slice_type_expr_triple_compare(const struct slice_slice_type_expr_triple *a, const struct slice_slice_type_expr_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : type_expr_compare(&a->third, &b->third);
}
struct ast_component_ref_list ast_component_ref_list_clone(struct ast_component_ref_list x) {
    struct ast_component_ref_list copy = COPY(x);
    return copy;
}
bool ast_component_ref_list_equal(struct ast_component_ref_list a, struct ast_component_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_component_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int ast_component_ref_list_compare(struct ast_component_ref_list a, struct ast_component_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_component_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_ref_list ast_file_ref_list_clone(struct ast_file_ref_list x) {
    struct ast_file_ref_list copy = COPY(x);
    return copy;
}
bool ast_file_ref_list_equal(struct ast_file_ref_list a, struct ast_file_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_file_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int ast_file_ref_list_compare(struct ast_file_ref_list a, struct ast_file_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_file_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct outer_ast_attr_list_mut_pair outer_ast_attr_list_mut_pair_clone(const struct outer_ast_attr_list_mut_pair *x) {
    return *x;
}
bool outer_ast_attr_list_mut_pair_equal(const struct outer_ast_attr_list_mut_pair *a, const struct outer_ast_attr_list_mut_pair *b) {
    return outer_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && ast_attr_list_equal((*a->second), (*b->second))));
}
int outer_ast_attr_list_mut_pair_compare(const struct outer_ast_attr_list_mut_pair *a, const struct outer_ast_attr_list_mut_pair *b) {
    int order = outer_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : ast_attr_list_compare((*a->second), (*b->second)));
}
struct outer_ast_attr_list_mut_pair_option outer_ast_attr_list_mut_pair_option_clone(struct outer_ast_attr_list_mut_pair_option x) {
    return x;
}
bool outer_ast_attr_list_mut_pair_option_equal(struct outer_ast_attr_list_mut_pair_option a, struct outer_ast_attr_list_mut_pair_option b) {
    return a.some == b.some && (!a.some || outer_ast_attr_list_mut_pair_equal(&a.value, &b.value));
}
int outer_ast_attr_list_mut_pair_option_compare(struct outer_ast_attr_list_mut_pair_option a, struct outer_ast_attr_list_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return outer_ast_attr_list_mut_pair_compare(&a.value, &b.value);
}
struct slice_sizing_calls_map slice_sizing_calls_map_clone(struct slice_sizing_calls_map x) {
    struct slice_sizing_calls_map copy = COPY(x);
    EACH (item, copy) {
        item->value = sizing_calls_clone(&item->value);
    }
    return copy;
}
bool slice_sizing_calls_map_equal(struct slice_sizing_calls_map a, struct slice_sizing_calls_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && sizing_calls_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_sizing_calls_map_compare(struct slice_sizing_calls_map a, struct slice_sizing_calls_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = sizing_calls_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_fragment_decl_ref_map slice_fragment_decl_ref_map_clone(struct slice_fragment_decl_ref_map x) {
    struct slice_fragment_decl_ref_map copy = COPY(x);
    return copy;
}
bool slice_fragment_decl_ref_map_equal(struct slice_fragment_decl_ref_map a, struct slice_fragment_decl_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && fragment_decl_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_fragment_decl_ref_map_compare(struct slice_fragment_decl_ref_map a, struct slice_fragment_decl_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : fragment_decl_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_option ast_node_option_clone(struct ast_node_option x) {
    struct ast_node_option copy = x;
    if (copy.some) copy.value = ast_node_clone(&copy.value);
    return copy;
}
bool ast_node_option_equal(struct ast_node_option a, struct ast_node_option b) {
    return a.some == b.some && (!a.some || ast_node_equal(&a.value, &b.value));
}
int ast_node_option_compare(struct ast_node_option a, struct ast_node_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_compare(&a.value, &b.value);
}
struct collection_op_option collection_op_option_clone(struct collection_op_option x) {
    return x;
}
bool collection_op_option_equal(struct collection_op_option a, struct collection_op_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int collection_op_option_compare(struct collection_op_option a, struct collection_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ast_file_partial_result ast_file_partial_result_clone(const struct ast_file_partial_result *x) {
    struct ast_file_partial_result copy = *x;
    if (copy.ok) copy.value = ast_file_clone(&copy.value);
    if (!copy.ok) copy.error = partial_clone(&copy.error);
    return copy;
}
bool ast_file_partial_result_equal(const struct ast_file_partial_result *a, const struct ast_file_partial_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_file_equal(&a->value, &b->value) : partial_equal(&a->error, &b->error);
}
int ast_file_partial_result_compare(const struct ast_file_partial_result *a, const struct ast_file_partial_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_file_compare(&a->value, &b->value) : partial_compare(&a->error, &b->error);
}
struct ast_file_partial_result_migrate_edit_list_pair ast_file_partial_result_migrate_edit_list_pair_clone(const struct ast_file_partial_result_migrate_edit_list_pair *x) {
    struct ast_file_partial_result_migrate_edit_list_pair copy = *x;
    copy.first = ast_file_partial_result_clone(&copy.first);
    copy.second = migrate_edit_list_clone(copy.second);
    return copy;
}
bool ast_file_partial_result_migrate_edit_list_pair_equal(const struct ast_file_partial_result_migrate_edit_list_pair *a, const struct ast_file_partial_result_migrate_edit_list_pair *b) {
    return ast_file_partial_result_equal(&a->first, &b->first) && migrate_edit_list_equal(a->second, b->second);
}
int ast_file_partial_result_migrate_edit_list_pair_compare(const struct ast_file_partial_result_migrate_edit_list_pair *a, const struct ast_file_partial_result_migrate_edit_list_pair *b) {
    int order = ast_file_partial_result_compare(&a->first, &b->first);
    return order ? order : migrate_edit_list_compare(a->second, b->second);
}
struct slice_route_path_param_decl_list_pair slice_route_path_param_decl_list_pair_clone(const struct slice_route_path_param_decl_list_pair *x) {
    struct slice_route_path_param_decl_list_pair copy = *x;
    copy.second = route_path_param_decl_list_clone(copy.second);
    return copy;
}
bool slice_route_path_param_decl_list_pair_equal(const struct slice_route_path_param_decl_list_pair *a, const struct slice_route_path_param_decl_list_pair *b) {
    return slice_equal(a->first, b->first) && route_path_param_decl_list_equal(a->second, b->second);
}
int slice_route_path_param_decl_list_pair_compare(const struct slice_route_path_param_decl_list_pair *a, const struct slice_route_path_param_decl_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : route_path_param_decl_list_compare(a->second, b->second);
}
struct ast_file_option ast_file_option_clone(struct ast_file_option x) {
    struct ast_file_option copy = x;
    if (copy.some) copy.value = ast_file_clone(&copy.value);
    return copy;
}
bool ast_file_option_equal(struct ast_file_option a, struct ast_file_option b) {
    return a.some == b.some && (!a.some || ast_file_equal(&a.value, &b.value));
}
int ast_file_option_compare(struct ast_file_option a, struct ast_file_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_file_compare(&a.value, &b.value);
}
struct ast_file_list ast_file_list_clone(struct ast_file_list x) {
    struct ast_file_list copy = COPY(x);
    EACH (item, copy) *item = ast_file_clone(item);
    return copy;
}
bool ast_file_list_equal(struct ast_file_list a, struct ast_file_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_file_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_file_list_compare(struct ast_file_list a, struct ast_file_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_file_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_fact_map slice_fact_map_clone(struct slice_fact_map x) {
    struct slice_fact_map copy = COPY(x);
    return copy;
}
bool slice_fact_map_equal(struct slice_fact_map a, struct slice_fact_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && fact_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_fact_map_compare(struct slice_fact_map a, struct slice_fact_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fact_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_ref_ast_component_ref_pair_list ast_file_ref_ast_component_ref_pair_list_clone(struct ast_file_ref_ast_component_ref_pair_list x) {
    struct ast_file_ref_ast_component_ref_pair_list copy = COPY(x);
    return copy;
}
bool ast_file_ref_ast_component_ref_pair_list_equal(struct ast_file_ref_ast_component_ref_pair_list a, struct ast_file_ref_ast_component_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_file_ref_ast_component_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_file_ref_ast_component_ref_pair_list_compare(struct ast_file_ref_ast_component_ref_pair_list a, struct ast_file_ref_ast_component_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_file_ref_ast_component_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_ref_ast_component_ref_pair ast_file_ref_ast_component_ref_pair_clone(struct ast_file_ref_ast_component_ref_pair x) {
    return x;
}
bool ast_file_ref_ast_component_ref_pair_equal(struct ast_file_ref_ast_component_ref_pair a, struct ast_file_ref_ast_component_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_file_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && ast_component_equal(a.second, b.second)));
}
int ast_file_ref_ast_component_ref_pair_compare(struct ast_file_ref_ast_component_ref_pair a, struct ast_file_ref_ast_component_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_file_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : ast_component_compare(a.second, b.second));
}
struct slice_field_default_pair_list slice_field_default_pair_list_clone(struct slice_field_default_pair_list x) {
    struct slice_field_default_pair_list copy = COPY(x);
    return copy;
}
bool slice_field_default_pair_list_equal(struct slice_field_default_pair_list a, struct slice_field_default_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_field_default_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_field_default_pair_list_compare(struct slice_field_default_pair_list a, struct slice_field_default_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_field_default_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_field_default_pair slice_field_default_pair_clone(const struct slice_field_default_pair *x) {
    return *x;
}
bool slice_field_default_pair_equal(const struct slice_field_default_pair *a, const struct slice_field_default_pair *b) {
    return slice_equal(a->first, b->first) && field_default_equal(&a->second, &b->second);
}
int slice_field_default_pair_compare(const struct slice_field_default_pair *a, const struct slice_field_default_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : field_default_compare(&a->second, &b->second);
}
struct expr_slice_option_pair expr_slice_option_pair_clone(const struct expr_slice_option_pair *x) {
    struct expr_slice_option_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    return copy;
}
bool expr_slice_option_pair_equal(const struct expr_slice_option_pair *a, const struct expr_slice_option_pair *b) {
    return expr_equal(&a->first, &b->first) && slice_option_equal(a->second, b->second);
}
int expr_slice_option_pair_compare(const struct expr_slice_option_pair *a, const struct expr_slice_option_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct ast_binding_option ast_binding_option_clone(struct ast_binding_option x) {
    struct ast_binding_option copy = x;
    if (copy.some) copy.value = ast_binding_clone(&copy.value);
    return copy;
}
bool ast_binding_option_equal(struct ast_binding_option a, struct ast_binding_option b) {
    return a.some == b.some && (!a.some || ast_binding_equal(&a.value, &b.value));
}
int ast_binding_option_compare(struct ast_binding_option a, struct ast_binding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_binding_compare(&a.value, &b.value);
}
struct expr_mut_slice_slice_pair_pair expr_mut_slice_slice_pair_pair_clone(const struct expr_mut_slice_slice_pair_pair *x) {
    return *x;
}
bool expr_mut_slice_slice_pair_pair_equal(const struct expr_mut_slice_slice_pair_pair *a, const struct expr_mut_slice_slice_pair_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && slice_slice_pair_equal(a->second, b->second);
}
int expr_mut_slice_slice_pair_pair_compare(const struct expr_mut_slice_slice_pair_pair *a, const struct expr_mut_slice_slice_pair_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : slice_slice_pair_compare(a->second, b->second);
}
struct expr_mut_slice_slice_pair_pair_option expr_mut_slice_slice_pair_pair_option_clone(struct expr_mut_slice_slice_pair_pair_option x) {
    return x;
}
bool expr_mut_slice_slice_pair_pair_option_equal(struct expr_mut_slice_slice_pair_pair_option a, struct expr_mut_slice_slice_pair_pair_option b) {
    return a.some == b.some && (!a.some || expr_mut_slice_slice_pair_pair_equal(&a.value, &b.value));
}
int expr_mut_slice_slice_pair_pair_option_compare(struct expr_mut_slice_slice_pair_pair_option a, struct expr_mut_slice_slice_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_mut_slice_slice_pair_pair_compare(&a.value, &b.value);
}
struct scope_kind_slice_pair scope_kind_slice_pair_clone(struct scope_kind_slice_pair x) {
    return x;
}
bool scope_kind_slice_pair_equal(struct scope_kind_slice_pair a, struct scope_kind_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int scope_kind_slice_pair_compare(struct scope_kind_slice_pair a, struct scope_kind_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct scope_kind_slice_pair_elsewhere_map scope_kind_slice_pair_elsewhere_map_clone(struct scope_kind_slice_pair_elsewhere_map x) {
    struct scope_kind_slice_pair_elsewhere_map copy = COPY(x);
    EACH (item, copy) {
        item->value = elsewhere_clone(&item->value);
    }
    return copy;
}
bool scope_kind_slice_pair_elsewhere_map_equal(struct scope_kind_slice_pair_elsewhere_map a, struct scope_kind_slice_pair_elsewhere_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_kind_slice_pair_equal(a.at[i].key, b.at[i].key) && elsewhere_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int scope_kind_slice_pair_elsewhere_map_compare(struct scope_kind_slice_pair_elsewhere_map a, struct scope_kind_slice_pair_elsewhere_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_kind_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = elsewhere_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_bool_pair syntax_span_bool_pair_clone(struct syntax_span_bool_pair x) {
    return x;
}
bool syntax_span_bool_pair_equal(struct syntax_span_bool_pair a, struct syntax_span_bool_pair b) {
    return syntax_span_equal(a.first, b.first) && a.second == b.second;
}
int syntax_span_bool_pair_compare(struct syntax_span_bool_pair a, struct syntax_span_bool_pair b) {
    int order = syntax_span_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct handler_switch_option handler_switch_option_clone(struct handler_switch_option x) {
    return x;
}
bool handler_switch_option_equal(struct handler_switch_option a, struct handler_switch_option b) {
    return a.some == b.some && (!a.some || handler_switch_equal(a.value, b.value));
}
int handler_switch_option_compare(struct handler_switch_option a, struct handler_switch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return handler_switch_compare(a.value, b.value);
}
struct expr_ref_handler_switch_option_pair expr_ref_handler_switch_option_pair_clone(struct expr_ref_handler_switch_option_pair x) {
    return x;
}
bool expr_ref_handler_switch_option_pair_equal(struct expr_ref_handler_switch_option_pair a, struct expr_ref_handler_switch_option_pair b) {
    return (a.first == b.first || (a.first && b.first && expr_equal(a.first, b.first))) && handler_switch_option_equal(a.second, b.second);
}
int expr_ref_handler_switch_option_pair_compare(struct expr_ref_handler_switch_option_pair a, struct expr_ref_handler_switch_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : expr_compare(a.first, b.first));
    return order ? order : handler_switch_option_compare(a.second, b.second);
}
struct bool_syntax_error_result bool_syntax_error_result_clone(const struct bool_syntax_error_result *x) {
    return *x;
}
bool bool_syntax_error_result_equal(const struct bool_syntax_error_result *a, const struct bool_syntax_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : syntax_error_equal(&a->error, &b->error);
}
int bool_syntax_error_result_compare(const struct bool_syntax_error_result *a, const struct bool_syntax_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : syntax_error_compare(&a->error, &b->error);
}
struct bool_syntax_error_result_option bool_syntax_error_result_option_clone(struct bool_syntax_error_result_option x) {
    return x;
}
bool bool_syntax_error_result_option_equal(struct bool_syntax_error_result_option a, struct bool_syntax_error_result_option b) {
    return a.some == b.some && (!a.some || bool_syntax_error_result_equal(&a.value, &b.value));
}
int bool_syntax_error_result_option_compare(struct bool_syntax_error_result_option a, struct bool_syntax_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_syntax_error_result_compare(&a.value, &b.value);
}
struct syntax_span_syntax_span_syntax_span_triple syntax_span_syntax_span_syntax_span_triple_clone(const struct syntax_span_syntax_span_syntax_span_triple *x) {
    return *x;
}
bool syntax_span_syntax_span_syntax_span_triple_equal(const struct syntax_span_syntax_span_syntax_span_triple *a, const struct syntax_span_syntax_span_syntax_span_triple *b) {
    return syntax_span_equal(a->first, b->first) && syntax_span_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int syntax_span_syntax_span_syntax_span_triple_compare(const struct syntax_span_syntax_span_syntax_span_triple *a, const struct syntax_span_syntax_span_syntax_span_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_syntax_error_migrate_edit_list_bool_tuple slice_syntax_error_migrate_edit_list_bool_tuple_clone(const struct slice_syntax_error_migrate_edit_list_bool_tuple *x) {
    struct slice_syntax_error_migrate_edit_list_bool_tuple copy = *x;
    copy.third = migrate_edit_list_clone(copy.third);
    return copy;
}
bool slice_syntax_error_migrate_edit_list_bool_tuple_equal(const struct slice_syntax_error_migrate_edit_list_bool_tuple *a, const struct slice_syntax_error_migrate_edit_list_bool_tuple *b) {
    return slice_equal(a->first, b->first) && syntax_error_equal(&a->second, &b->second) && migrate_edit_list_equal(a->third, b->third) && a->fourth == b->fourth;
}
int slice_syntax_error_migrate_edit_list_bool_tuple_compare(const struct slice_syntax_error_migrate_edit_list_bool_tuple *a, const struct slice_syntax_error_migrate_edit_list_bool_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = syntax_error_compare(&a->second, &b->second);
    if (!order) order = migrate_edit_list_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct slice_syntax_span_bool_triple slice_syntax_span_bool_triple_clone(const struct slice_syntax_span_bool_triple *x) {
    return *x;
}
bool slice_syntax_span_bool_triple_equal(const struct slice_syntax_span_bool_triple *a, const struct slice_syntax_span_bool_triple *b) {
    return slice_equal(a->first, b->first) && syntax_span_equal(a->second, b->second) && a->third == b->third;
}
int slice_syntax_span_bool_triple_compare(const struct slice_syntax_span_bool_triple *a, const struct slice_syntax_span_bool_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct ast_component_syntax_error_result ast_component_syntax_error_result_clone(const struct ast_component_syntax_error_result *x) {
    struct ast_component_syntax_error_result copy = *x;
    if (copy.ok) copy.value = ast_component_clone(&copy.value);
    return copy;
}
bool ast_component_syntax_error_result_equal(const struct ast_component_syntax_error_result *a, const struct ast_component_syntax_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_component_equal(&a->value, &b->value) : syntax_error_equal(&a->error, &b->error);
}
int ast_component_syntax_error_result_compare(const struct ast_component_syntax_error_result *a, const struct ast_component_syntax_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_component_compare(&a->value, &b->value) : syntax_error_compare(&a->error, &b->error);
}
struct ast_component_syntax_error_result_option ast_component_syntax_error_result_option_clone(struct ast_component_syntax_error_result_option x) {
    struct ast_component_syntax_error_result_option copy = x;
    if (copy.some) copy.value = ast_component_syntax_error_result_clone(&copy.value);
    return copy;
}
bool ast_component_syntax_error_result_option_equal(struct ast_component_syntax_error_result_option a, struct ast_component_syntax_error_result_option b) {
    return a.some == b.some && (!a.some || ast_component_syntax_error_result_equal(&a.value, &b.value));
}
int ast_component_syntax_error_result_option_compare(struct ast_component_syntax_error_result_option a, struct ast_component_syntax_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_component_syntax_error_result_compare(&a.value, &b.value);
}
struct effect_list effect_list_clone(struct effect_list x) {
    struct effect_list copy = COPY(x);
    return copy;
}
bool effect_list_equal(struct effect_list a, struct effect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(effect_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int effect_list_compare(struct effect_list a, struct effect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = effect_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lex_error_list lex_error_list_clone(struct lex_error_list x) {
    struct lex_error_list copy = COPY(x);
    return copy;
}
bool lex_error_list_equal(struct lex_error_list a, struct lex_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lex_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lex_error_list_compare(struct lex_error_list a, struct lex_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lex_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lexer_token_list_raw_token_list_lex_error_list_triple lexer_token_list_raw_token_list_lex_error_list_triple_clone(const struct lexer_token_list_raw_token_list_lex_error_list_triple *x) {
    struct lexer_token_list_raw_token_list_lex_error_list_triple copy = *x;
    copy.first = lexer_token_list_clone(copy.first);
    copy.second = raw_token_list_clone(copy.second);
    copy.third = lex_error_list_clone(copy.third);
    return copy;
}
bool lexer_token_list_raw_token_list_lex_error_list_triple_equal(const struct lexer_token_list_raw_token_list_lex_error_list_triple *a, const struct lexer_token_list_raw_token_list_lex_error_list_triple *b) {
    return lexer_token_list_equal(a->first, b->first) && raw_token_list_equal(a->second, b->second) && lex_error_list_equal(a->third, b->third);
}
int lexer_token_list_raw_token_list_lex_error_list_triple_compare(const struct lexer_token_list_raw_token_list_lex_error_list_triple *a, const struct lexer_token_list_raw_token_list_lex_error_list_triple *b) {
    int order = lexer_token_list_compare(a->first, b->first);
    if (!order) order = raw_token_list_compare(a->second, b->second);
    return order ? order : lex_error_list_compare(a->third, b->third);
}
struct lexer_token_list_lex_error_list_pair lexer_token_list_lex_error_list_pair_clone(const struct lexer_token_list_lex_error_list_pair *x) {
    struct lexer_token_list_lex_error_list_pair copy = *x;
    copy.first = lexer_token_list_clone(copy.first);
    copy.second = lex_error_list_clone(copy.second);
    return copy;
}
bool lexer_token_list_lex_error_list_pair_equal(const struct lexer_token_list_lex_error_list_pair *a, const struct lexer_token_list_lex_error_list_pair *b) {
    return lexer_token_list_equal(a->first, b->first) && lex_error_list_equal(a->second, b->second);
}
int lexer_token_list_lex_error_list_pair_compare(const struct lexer_token_list_lex_error_list_pair *a, const struct lexer_token_list_lex_error_list_pair *b) {
    int order = lexer_token_list_compare(a->first, b->first);
    return order ? order : lex_error_list_compare(a->second, b->second);
}
struct route_param_option route_param_option_clone(struct route_param_option x) {
    return x;
}
bool route_param_option_equal(struct route_param_option a, struct route_param_option b) {
    return a.some == b.some && (!a.some || route_param_equal(&a.value, &b.value));
}
int route_param_option_compare(struct route_param_option a, struct route_param_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_param_compare(&a.value, &b.value);
}
struct slice_syntax_span_pair_ref_list slice_syntax_span_pair_ref_list_clone(struct slice_syntax_span_pair_ref_list x) {
    struct slice_syntax_span_pair_ref_list copy = COPY(x);
    return copy;
}
bool slice_syntax_span_pair_ref_list_equal(struct slice_syntax_span_pair_ref_list a, struct slice_syntax_span_pair_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && slice_syntax_span_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int slice_syntax_span_pair_ref_list_compare(struct slice_syntax_span_pair_ref_list a, struct slice_syntax_span_pair_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : slice_syntax_span_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_fact_map_list slice_fact_map_list_clone(struct slice_fact_map_list x) {
    struct slice_fact_map_list copy = COPY(x);
    EACH (item, copy) *item = slice_fact_map_clone((*item));
    return copy;
}
bool slice_fact_map_list_equal(struct slice_fact_map_list a, struct slice_fact_map_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_fact_map_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_fact_map_list_compare(struct slice_fact_map_list a, struct slice_fact_map_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_fact_map_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fact_option fact_option_clone(struct fact_option x) {
    return x;
}
bool fact_option_equal(struct fact_option a, struct fact_option b) {
    return a.some == b.some && (!a.some || fact_equal(a.value, b.value));
}
int fact_option_compare(struct fact_option a, struct fact_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fact_compare(a.value, b.value);
}
struct match_pattern_ref_list match_pattern_ref_list_clone(struct match_pattern_ref_list x) {
    struct match_pattern_ref_list copy = COPY(x);
    return copy;
}
bool match_pattern_ref_list_equal(struct match_pattern_ref_list a, struct match_pattern_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && match_pattern_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int match_pattern_ref_list_compare(struct match_pattern_ref_list a, struct match_pattern_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : match_pattern_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_list_mut_list ast_node_list_mut_list_clone(struct ast_node_list_mut_list x) {
    struct ast_node_list_mut_list copy = COPY(x);
    return copy;
}
bool ast_node_list_mut_list_equal(struct ast_node_list_mut_list a, struct ast_node_list_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_node_list_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int ast_node_list_mut_list_compare(struct ast_node_list_mut_list a, struct ast_node_list_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_node_list_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_ref_list ast_node_ref_list_clone(struct ast_node_ref_list x) {
    struct ast_node_ref_list copy = COPY(x);
    return copy;
}
bool ast_node_ref_list_equal(struct ast_node_ref_list a, struct ast_node_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_node_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int ast_node_ref_list_compare(struct ast_node_ref_list a, struct ast_node_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_node_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_mut_list expr_mut_list_clone(struct expr_mut_list x) {
    struct expr_mut_list copy = COPY(x);
    return copy;
}
bool expr_mut_list_equal(struct expr_mut_list a, struct expr_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && expr_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int expr_mut_list_compare(struct expr_mut_list a, struct expr_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : expr_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stmt_list_list stmt_list_list_clone(struct stmt_list_list x) {
    struct stmt_list_list copy = COPY(x);
    EACH (item, copy) *item = stmt_list_clone((*item));
    return copy;
}
bool stmt_list_list_equal(struct stmt_list_list a, struct stmt_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stmt_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int stmt_list_list_compare(struct stmt_list_list a, struct stmt_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stmt_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stmt_list_mut_binds_pair_list stmt_list_mut_binds_pair_list_clone(struct stmt_list_mut_binds_pair_list x) {
    struct stmt_list_mut_binds_pair_list copy = COPY(x);
    EACH (item, copy) *item = stmt_list_mut_binds_pair_clone(item);
    return copy;
}
bool stmt_list_mut_binds_pair_list_equal(struct stmt_list_mut_binds_pair_list a, struct stmt_list_mut_binds_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stmt_list_mut_binds_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stmt_list_mut_binds_pair_list_compare(struct stmt_list_mut_binds_pair_list a, struct stmt_list_mut_binds_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stmt_list_mut_binds_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stmt_list_mut_binds_pair stmt_list_mut_binds_pair_clone(const struct stmt_list_mut_binds_pair *x) {
    struct stmt_list_mut_binds_pair copy = *x;
    copy.second = binds_clone(&copy.second);
    return copy;
}
bool stmt_list_mut_binds_pair_equal(const struct stmt_list_mut_binds_pair *a, const struct stmt_list_mut_binds_pair *b) {
    return (a->first == b->first || (a->first && b->first && stmt_list_equal((*a->first), (*b->first)))) && binds_equal(&a->second, &b->second);
}
int stmt_list_mut_binds_pair_compare(const struct stmt_list_mut_binds_pair *a, const struct stmt_list_mut_binds_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : stmt_list_compare((*a->first), (*b->first)));
    return order ? order : binds_compare(&a->second, &b->second);
}
struct size_resource_decl_ref_pair size_resource_decl_ref_pair_clone(struct size_resource_decl_ref_pair x) {
    return x;
}
bool size_resource_decl_ref_pair_equal(struct size_resource_decl_ref_pair a, struct size_resource_decl_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && resource_decl_equal(a.second, b.second)));
}
int size_resource_decl_ref_pair_compare(struct size_resource_decl_ref_pair a, struct size_resource_decl_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : resource_decl_compare(a.second, b.second));
}
struct size_resource_decl_ref_pair_option size_resource_decl_ref_pair_option_clone(struct size_resource_decl_ref_pair_option x) {
    return x;
}
bool size_resource_decl_ref_pair_option_equal(struct size_resource_decl_ref_pair_option a, struct size_resource_decl_ref_pair_option b) {
    return a.some == b.some && (!a.some || size_resource_decl_ref_pair_equal(a.value, b.value));
}
int size_resource_decl_ref_pair_option_compare(struct size_resource_decl_ref_pair_option a, struct size_resource_decl_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_resource_decl_ref_pair_compare(a.value, b.value);
}
struct syntax_span_collection_write_ref_pair_list syntax_span_collection_write_ref_pair_list_clone(struct syntax_span_collection_write_ref_pair_list x) {
    struct syntax_span_collection_write_ref_pair_list copy = COPY(x);
    return copy;
}
bool syntax_span_collection_write_ref_pair_list_equal(struct syntax_span_collection_write_ref_pair_list a, struct syntax_span_collection_write_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_collection_write_ref_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_collection_write_ref_pair_list_compare(struct syntax_span_collection_write_ref_pair_list a, struct syntax_span_collection_write_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_collection_write_ref_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_collection_write_ref_pair syntax_span_collection_write_ref_pair_clone(const struct syntax_span_collection_write_ref_pair *x) {
    return *x;
}
bool syntax_span_collection_write_ref_pair_equal(const struct syntax_span_collection_write_ref_pair *a, const struct syntax_span_collection_write_ref_pair *b) {
    return syntax_span_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && collection_write_equal(a->second, b->second)));
}
int syntax_span_collection_write_ref_pair_compare(const struct syntax_span_collection_write_ref_pair *a, const struct syntax_span_collection_write_ref_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : collection_write_compare(a->second, b->second));
}
struct scalar_refinement_option scalar_refinement_option_clone(struct scalar_refinement_option x) {
    return x;
}
bool scalar_refinement_option_equal(struct scalar_refinement_option a, struct scalar_refinement_option b) {
    return a.some == b.some && (!a.some || scalar_refinement_equal(&a.value, &b.value));
}
int scalar_refinement_option_compare(struct scalar_refinement_option a, struct scalar_refinement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scalar_refinement_compare(&a.value, &b.value);
}
struct syntax_span_expr_ast_node_list_triple_list syntax_span_expr_ast_node_list_triple_list_clone(struct syntax_span_expr_ast_node_list_triple_list x) {
    struct syntax_span_expr_ast_node_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = syntax_span_expr_ast_node_list_triple_clone(item);
    return copy;
}
bool syntax_span_expr_ast_node_list_triple_list_equal(struct syntax_span_expr_ast_node_list_triple_list a, struct syntax_span_expr_ast_node_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_expr_ast_node_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_expr_ast_node_list_triple_list_compare(struct syntax_span_expr_ast_node_list_triple_list a, struct syntax_span_expr_ast_node_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_expr_ast_node_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_expr_ast_node_list_triple syntax_span_expr_ast_node_list_triple_clone(const struct syntax_span_expr_ast_node_list_triple *x) {
    struct syntax_span_expr_ast_node_list_triple copy = *x;
    copy.second = expr_clone(&copy.second);
    copy.third = ast_node_list_clone(copy.third);
    return copy;
}
bool syntax_span_expr_ast_node_list_triple_equal(const struct syntax_span_expr_ast_node_list_triple *a, const struct syntax_span_expr_ast_node_list_triple *b) {
    return syntax_span_equal(a->first, b->first) && expr_equal(&a->second, &b->second) && ast_node_list_equal(a->third, b->third);
}
int syntax_span_expr_ast_node_list_triple_compare(const struct syntax_span_expr_ast_node_list_triple *a, const struct syntax_span_expr_ast_node_list_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = expr_compare(&a->second, &b->second);
    return order ? order : ast_node_list_compare(a->third, b->third);
}
struct match_pattern_ast_node_list_syntax_span_triple match_pattern_ast_node_list_syntax_span_triple_clone(const struct match_pattern_ast_node_list_syntax_span_triple *x) {
    struct match_pattern_ast_node_list_syntax_span_triple copy = *x;
    copy.first = match_pattern_clone(&copy.first);
    copy.second = ast_node_list_clone(copy.second);
    return copy;
}
bool match_pattern_ast_node_list_syntax_span_triple_equal(const struct match_pattern_ast_node_list_syntax_span_triple *a, const struct match_pattern_ast_node_list_syntax_span_triple *b) {
    return match_pattern_equal(&a->first, &b->first) && ast_node_list_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int match_pattern_ast_node_list_syntax_span_triple_compare(const struct match_pattern_ast_node_list_syntax_span_triple *a, const struct match_pattern_ast_node_list_syntax_span_triple *b) {
    int order = match_pattern_compare(&a->first, &b->first);
    if (!order) order = ast_node_list_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_syntax_span_slice_syntax_span_pair_option_triple slice_syntax_span_slice_syntax_span_pair_option_triple_clone(const struct slice_syntax_span_slice_syntax_span_pair_option_triple *x) {
    return *x;
}
bool slice_syntax_span_slice_syntax_span_pair_option_triple_equal(const struct slice_syntax_span_slice_syntax_span_pair_option_triple *a, const struct slice_syntax_span_slice_syntax_span_pair_option_triple *b) {
    return slice_equal(a->first, b->first) && syntax_span_equal(a->second, b->second) && slice_syntax_span_pair_option_equal(a->third, b->third);
}
int slice_syntax_span_slice_syntax_span_pair_option_triple_compare(const struct slice_syntax_span_slice_syntax_span_pair_option_triple *a, const struct slice_syntax_span_slice_syntax_span_pair_option_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : slice_syntax_span_pair_option_compare(a->third, b->third);
}
struct syntax_span_served_from_option_pair syntax_span_served_from_option_pair_clone(const struct syntax_span_served_from_option_pair *x) {
    struct syntax_span_served_from_option_pair copy = *x;
    copy.second = served_from_option_clone(copy.second);
    return copy;
}
bool syntax_span_served_from_option_pair_equal(const struct syntax_span_served_from_option_pair *a, const struct syntax_span_served_from_option_pair *b) {
    return syntax_span_equal(a->first, b->first) && served_from_option_equal(a->second, b->second);
}
int syntax_span_served_from_option_pair_compare(const struct syntax_span_served_from_option_pair *a, const struct syntax_span_served_from_option_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : served_from_option_compare(a->second, b->second);
}
struct call_failure_kind_option call_failure_kind_option_clone(struct call_failure_kind_option x) {
    return x;
}
bool call_failure_kind_option_equal(struct call_failure_kind_option a, struct call_failure_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int call_failure_kind_option_compare(struct call_failure_kind_option a, struct call_failure_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ast_attr_list_ast_attr_list_pair ast_attr_list_ast_attr_list_pair_clone(const struct ast_attr_list_ast_attr_list_pair *x) {
    struct ast_attr_list_ast_attr_list_pair copy = *x;
    copy.first = ast_attr_list_clone(copy.first);
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool ast_attr_list_ast_attr_list_pair_equal(const struct ast_attr_list_ast_attr_list_pair *a, const struct ast_attr_list_ast_attr_list_pair *b) {
    return ast_attr_list_equal(a->first, b->first) && ast_attr_list_equal(a->second, b->second);
}
int ast_attr_list_ast_attr_list_pair_compare(const struct ast_attr_list_ast_attr_list_pair *a, const struct ast_attr_list_ast_attr_list_pair *b) {
    int order = ast_attr_list_compare(a->first, b->first);
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct bin_op_f64_pair bin_op_f64_pair_clone(struct bin_op_f64_pair x) {
    return x;
}
bool bin_op_f64_pair_equal(struct bin_op_f64_pair a, struct bin_op_f64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bin_op_f64_pair_compare(struct bin_op_f64_pair a, struct bin_op_f64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bin_op_f64_pair_option bin_op_f64_pair_option_clone(struct bin_op_f64_pair_option x) {
    return x;
}
bool bin_op_f64_pair_option_equal(struct bin_op_f64_pair_option a, struct bin_op_f64_pair_option b) {
    return a.some == b.some && (!a.some || bin_op_f64_pair_equal(a.value, b.value));
}
int bin_op_f64_pair_option_compare(struct bin_op_f64_pair_option a, struct bin_op_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bin_op_f64_pair_compare(a.value, b.value);
}
struct cst_mark_option cst_mark_option_clone(struct cst_mark_option x) {
    return x;
}
bool cst_mark_option_equal(struct cst_mark_option a, struct cst_mark_option b) {
    return a.some == b.some && (!a.some || cst_mark_equal(a.value, b.value));
}
int cst_mark_option_compare(struct cst_mark_option a, struct cst_mark_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return cst_mark_compare(a.value, b.value);
}
struct ast_node_list_x2 ast_node_list_x2_clone(const struct ast_node_list_x2 *x) {
    struct ast_node_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = ast_node_list_clone(copy.at[i]);
    return copy;
}
bool ast_node_list_x2_equal(const struct ast_node_list_x2 *a, const struct ast_node_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(ast_node_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int ast_node_list_x2_compare(const struct ast_node_list_x2 *a, const struct ast_node_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = ast_node_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct outcome_variant_option outcome_variant_option_clone(struct outcome_variant_option x) {
    return x;
}
bool outcome_variant_option_equal(struct outcome_variant_option a, struct outcome_variant_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int outcome_variant_option_compare(struct outcome_variant_option a, struct outcome_variant_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ast_binding_ref_list ast_binding_ref_list_clone(struct ast_binding_ref_list x) {
    struct ast_binding_ref_list copy = COPY(x);
    return copy;
}
bool ast_binding_ref_list_equal(struct ast_binding_ref_list a, struct ast_binding_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_binding_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int ast_binding_ref_list_compare(struct ast_binding_ref_list a, struct ast_binding_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_binding_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct authored_attribute_list authored_attribute_list_clone(struct authored_attribute_list x) {
    struct authored_attribute_list copy = COPY(x);
    return copy;
}
bool authored_attribute_list_equal(struct authored_attribute_list a, struct authored_attribute_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(authored_attribute_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int authored_attribute_list_compare(struct authored_attribute_list a, struct authored_attribute_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = authored_attribute_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct test_steps_step_list_test_steps_step_list_pair test_steps_step_list_test_steps_step_list_pair_clone(const struct test_steps_step_list_test_steps_step_list_pair *x) {
    struct test_steps_step_list_test_steps_step_list_pair copy = *x;
    copy.first = test_steps_step_list_clone(copy.first);
    copy.second = test_steps_step_list_clone(copy.second);
    return copy;
}
bool test_steps_step_list_test_steps_step_list_pair_equal(const struct test_steps_step_list_test_steps_step_list_pair *a, const struct test_steps_step_list_test_steps_step_list_pair *b) {
    return test_steps_step_list_equal(a->first, b->first) && test_steps_step_list_equal(a->second, b->second);
}
int test_steps_step_list_test_steps_step_list_pair_compare(const struct test_steps_step_list_test_steps_step_list_pair *a, const struct test_steps_step_list_test_steps_step_list_pair *b) {
    int order = test_steps_step_list_compare(a->first, b->first);
    return order ? order : test_steps_step_list_compare(a->second, b->second);
}
struct instance_ref_slice_pair_list instance_ref_slice_pair_list_clone(struct instance_ref_slice_pair_list x) {
    struct instance_ref_slice_pair_list copy = COPY(x);
    return copy;
}
bool instance_ref_slice_pair_list_equal(struct instance_ref_slice_pair_list a, struct instance_ref_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(instance_ref_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int instance_ref_slice_pair_list_compare(struct instance_ref_slice_pair_list a, struct instance_ref_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = instance_ref_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct instance_ref_slice_pair instance_ref_slice_pair_clone(struct instance_ref_slice_pair x) {
    return x;
}
bool instance_ref_slice_pair_equal(struct instance_ref_slice_pair a, struct instance_ref_slice_pair b) {
    return (a.first == b.first || (a.first && b.first && instance_equal(a.first, b.first))) && slice_equal(a.second, b.second);
}
int instance_ref_slice_pair_compare(struct instance_ref_slice_pair a, struct instance_ref_slice_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : instance_compare(a.first, b.first));
    return order ? order : slice_compare(a.second, b.second);
}
struct expr_expr_option_pair expr_expr_option_pair_clone(const struct expr_expr_option_pair *x) {
    struct expr_expr_option_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = expr_option_clone(copy.second);
    return copy;
}
bool expr_expr_option_pair_equal(const struct expr_expr_option_pair *a, const struct expr_expr_option_pair *b) {
    return expr_equal(&a->first, &b->first) && expr_option_equal(a->second, b->second);
}
int expr_expr_option_pair_compare(const struct expr_expr_option_pair *a, const struct expr_expr_option_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : expr_option_compare(a->second, b->second);
}
struct expr_expr_option_pair_option expr_expr_option_pair_option_clone(struct expr_expr_option_pair_option x) {
    struct expr_expr_option_pair_option copy = x;
    if (copy.some) copy.value = expr_expr_option_pair_clone(&copy.value);
    return copy;
}
bool expr_expr_option_pair_option_equal(struct expr_expr_option_pair_option a, struct expr_expr_option_pair_option b) {
    return a.some == b.some && (!a.some || expr_expr_option_pair_equal(&a.value, &b.value));
}
int expr_expr_option_pair_option_compare(struct expr_expr_option_pair_option a, struct expr_expr_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_expr_option_pair_compare(&a.value, &b.value);
}
struct syntax_span_routes_line_list_syntax_span_list_triple syntax_span_routes_line_list_syntax_span_list_triple_clone(const struct syntax_span_routes_line_list_syntax_span_list_triple *x) {
    struct syntax_span_routes_line_list_syntax_span_list_triple copy = *x;
    copy.second = routes_line_list_clone(copy.second);
    copy.third = syntax_span_list_clone(copy.third);
    return copy;
}
bool syntax_span_routes_line_list_syntax_span_list_triple_equal(const struct syntax_span_routes_line_list_syntax_span_list_triple *a, const struct syntax_span_routes_line_list_syntax_span_list_triple *b) {
    return syntax_span_equal(a->first, b->first) && routes_line_list_equal(a->second, b->second) && syntax_span_list_equal(a->third, b->third);
}
int syntax_span_routes_line_list_syntax_span_list_triple_compare(const struct syntax_span_routes_line_list_syntax_span_list_triple *a, const struct syntax_span_routes_line_list_syntax_span_list_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = routes_line_list_compare(a->second, b->second);
    return order ? order : syntax_span_list_compare(a->third, b->third);
}
struct size_syntax_span_pair size_syntax_span_pair_clone(const struct size_syntax_span_pair *x) {
    return *x;
}
bool size_syntax_span_pair_equal(const struct size_syntax_span_pair *a, const struct size_syntax_span_pair *b) {
    return a->first == b->first && syntax_span_equal(a->second, b->second);
}
int size_syntax_span_pair_compare(const struct size_syntax_span_pair *a, const struct size_syntax_span_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct size_stmt_list_pair_list size_stmt_list_pair_list_clone(struct size_stmt_list_pair_list x) {
    struct size_stmt_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_stmt_list_pair_clone(item);
    return copy;
}
bool size_stmt_list_pair_list_equal(struct size_stmt_list_pair_list a, struct size_stmt_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_stmt_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_stmt_list_pair_list_compare(struct size_stmt_list_pair_list a, struct size_stmt_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_stmt_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_stmt_list_pair size_stmt_list_pair_clone(const struct size_stmt_list_pair *x) {
    struct size_stmt_list_pair copy = *x;
    copy.second = stmt_list_clone(copy.second);
    return copy;
}
bool size_stmt_list_pair_equal(const struct size_stmt_list_pair *a, const struct size_stmt_list_pair *b) {
    return a->first == b->first && stmt_list_equal(a->second, b->second);
}
int size_stmt_list_pair_compare(const struct size_stmt_list_pair *a, const struct size_stmt_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : stmt_list_compare(a->second, b->second);
}
struct requires_clause_list_stmt_list_pair requires_clause_list_stmt_list_pair_clone(const struct requires_clause_list_stmt_list_pair *x) {
    struct requires_clause_list_stmt_list_pair copy = *x;
    copy.first = requires_clause_list_clone(copy.first);
    copy.second = stmt_list_clone(copy.second);
    return copy;
}
bool requires_clause_list_stmt_list_pair_equal(const struct requires_clause_list_stmt_list_pair *a, const struct requires_clause_list_stmt_list_pair *b) {
    return requires_clause_list_equal(a->first, b->first) && stmt_list_equal(a->second, b->second);
}
int requires_clause_list_stmt_list_pair_compare(const struct requires_clause_list_stmt_list_pair *a, const struct requires_clause_list_stmt_list_pair *b) {
    int order = requires_clause_list_compare(a->first, b->first);
    return order ? order : stmt_list_compare(a->second, b->second);
}
struct collection_form_list collection_form_list_clone(struct collection_form_list x) {
    struct collection_form_list copy = COPY(x);
    return copy;
}
bool collection_form_list_equal(struct collection_form_list a, struct collection_form_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int collection_form_list_compare(struct collection_form_list a, struct collection_form_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct subst_replacement_option subst_replacement_option_clone(struct subst_replacement_option x) {
    return x;
}
bool subst_replacement_option_equal(struct subst_replacement_option a, struct subst_replacement_option b) {
    return a.some == b.some && (!a.some || subst_replacement_equal(&a.value, &b.value));
}
int subst_replacement_option_compare(struct subst_replacement_option a, struct subst_replacement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return subst_replacement_compare(&a.value, &b.value);
}
struct match_pattern_stmt_list_syntax_span_triple match_pattern_stmt_list_syntax_span_triple_clone(const struct match_pattern_stmt_list_syntax_span_triple *x) {
    struct match_pattern_stmt_list_syntax_span_triple copy = *x;
    copy.first = match_pattern_clone(&copy.first);
    copy.second = stmt_list_clone(copy.second);
    return copy;
}
bool match_pattern_stmt_list_syntax_span_triple_equal(const struct match_pattern_stmt_list_syntax_span_triple *a, const struct match_pattern_stmt_list_syntax_span_triple *b) {
    return match_pattern_equal(&a->first, &b->first) && stmt_list_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int match_pattern_stmt_list_syntax_span_triple_compare(const struct match_pattern_stmt_list_syntax_span_triple *a, const struct match_pattern_stmt_list_syntax_span_triple *b) {
    int order = match_pattern_compare(&a->first, &b->first);
    if (!order) order = stmt_list_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct match_pattern_expr_syntax_span_triple match_pattern_expr_syntax_span_triple_clone(const struct match_pattern_expr_syntax_span_triple *x) {
    struct match_pattern_expr_syntax_span_triple copy = *x;
    copy.first = match_pattern_clone(&copy.first);
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool match_pattern_expr_syntax_span_triple_equal(const struct match_pattern_expr_syntax_span_triple *a, const struct match_pattern_expr_syntax_span_triple *b) {
    return match_pattern_equal(&a->first, &b->first) && expr_equal(&a->second, &b->second) && syntax_span_equal(a->third, b->third);
}
int match_pattern_expr_syntax_span_triple_compare(const struct match_pattern_expr_syntax_span_triple *a, const struct match_pattern_expr_syntax_span_triple *b) {
    int order = match_pattern_compare(&a->first, &b->first);
    if (!order) order = expr_compare(&a->second, &b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct expr_ref_binds_pair_list expr_ref_binds_pair_list_clone(struct expr_ref_binds_pair_list x) {
    struct expr_ref_binds_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_ref_binds_pair_clone(item);
    return copy;
}
bool expr_ref_binds_pair_list_equal(struct expr_ref_binds_pair_list a, struct expr_ref_binds_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_binds_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_binds_pair_list_compare(struct expr_ref_binds_pair_list a, struct expr_ref_binds_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_binds_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_binds_pair expr_ref_binds_pair_clone(const struct expr_ref_binds_pair *x) {
    struct expr_ref_binds_pair copy = *x;
    copy.second = binds_clone(&copy.second);
    return copy;
}
bool expr_ref_binds_pair_equal(const struct expr_ref_binds_pair *a, const struct expr_ref_binds_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && binds_equal(&a->second, &b->second);
}
int expr_ref_binds_pair_compare(const struct expr_ref_binds_pair *a, const struct expr_ref_binds_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : binds_compare(&a->second, &b->second);
}
struct expr_ref_binds_pair_option expr_ref_binds_pair_option_clone(struct expr_ref_binds_pair_option x) {
    struct expr_ref_binds_pair_option copy = x;
    if (copy.some) copy.value = expr_ref_binds_pair_clone(&copy.value);
    return copy;
}
bool expr_ref_binds_pair_option_equal(struct expr_ref_binds_pair_option a, struct expr_ref_binds_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_binds_pair_equal(&a.value, &b.value));
}
int expr_ref_binds_pair_option_compare(struct expr_ref_binds_pair_option a, struct expr_ref_binds_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_binds_pair_compare(&a.value, &b.value);
}
struct expr_mut_binds_pair_list expr_mut_binds_pair_list_clone(struct expr_mut_binds_pair_list x) {
    struct expr_mut_binds_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_mut_binds_pair_clone(item);
    return copy;
}
bool expr_mut_binds_pair_list_equal(struct expr_mut_binds_pair_list a, struct expr_mut_binds_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_mut_binds_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_mut_binds_pair_list_compare(struct expr_mut_binds_pair_list a, struct expr_mut_binds_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_mut_binds_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_mut_binds_pair expr_mut_binds_pair_clone(const struct expr_mut_binds_pair *x) {
    struct expr_mut_binds_pair copy = *x;
    copy.second = binds_clone(&copy.second);
    return copy;
}
bool expr_mut_binds_pair_equal(const struct expr_mut_binds_pair *a, const struct expr_mut_binds_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && binds_equal(&a->second, &b->second);
}
int expr_mut_binds_pair_compare(const struct expr_mut_binds_pair *a, const struct expr_mut_binds_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : binds_compare(&a->second, &b->second);
}
struct expr_option_expr_option_pair expr_option_expr_option_pair_clone(const struct expr_option_expr_option_pair *x) {
    struct expr_option_expr_option_pair copy = *x;
    copy.first = expr_option_clone(copy.first);
    copy.second = expr_option_clone(copy.second);
    return copy;
}
bool expr_option_expr_option_pair_equal(const struct expr_option_expr_option_pair *a, const struct expr_option_expr_option_pair *b) {
    return expr_option_equal(a->first, b->first) && expr_option_equal(a->second, b->second);
}
int expr_option_expr_option_pair_compare(const struct expr_option_expr_option_pair *a, const struct expr_option_expr_option_pair *b) {
    int order = expr_option_compare(a->first, b->first);
    return order ? order : expr_option_compare(a->second, b->second);
}
struct expr_option_expr_option_pair_option expr_option_expr_option_pair_option_clone(struct expr_option_expr_option_pair_option x) {
    struct expr_option_expr_option_pair_option copy = x;
    if (copy.some) copy.value = expr_option_expr_option_pair_clone(&copy.value);
    return copy;
}
bool expr_option_expr_option_pair_option_equal(struct expr_option_expr_option_pair_option a, struct expr_option_expr_option_pair_option b) {
    return a.some == b.some && (!a.some || expr_option_expr_option_pair_equal(&a.value, &b.value));
}
int expr_option_expr_option_pair_option_compare(struct expr_option_expr_option_pair_option a, struct expr_option_expr_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_option_expr_option_pair_compare(&a.value, &b.value);
}
struct size_expr_pair_list size_expr_pair_list_clone(struct size_expr_pair_list x) {
    struct size_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_expr_pair_clone(item);
    return copy;
}
bool size_expr_pair_list_equal(struct size_expr_pair_list a, struct size_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_expr_pair_list_compare(struct size_expr_pair_list a, struct size_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_expr_pair size_expr_pair_clone(const struct size_expr_pair *x) {
    struct size_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool size_expr_pair_equal(const struct size_expr_pair *a, const struct size_expr_pair *b) {
    return a->first == b->first && expr_equal(&a->second, &b->second);
}
int size_expr_pair_compare(const struct size_expr_pair *a, const struct size_expr_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct motion_part_list motion_part_list_clone(struct motion_part_list x) {
    struct motion_part_list copy = COPY(x);
    return copy;
}
bool motion_part_list_equal(struct motion_part_list a, struct motion_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(motion_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int motion_part_list_compare(struct motion_part_list a, struct motion_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = motion_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_id_carrier_pair slice_id_carrier_pair_clone(struct slice_id_carrier_pair x) {
    return x;
}
bool slice_id_carrier_pair_equal(struct slice_id_carrier_pair a, struct slice_id_carrier_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_id_carrier_pair_compare(struct slice_id_carrier_pair a, struct slice_id_carrier_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct match_pattern_syntax_span_pair match_pattern_syntax_span_pair_clone(const struct match_pattern_syntax_span_pair *x) {
    struct match_pattern_syntax_span_pair copy = *x;
    copy.first = match_pattern_clone(&copy.first);
    return copy;
}
bool match_pattern_syntax_span_pair_equal(const struct match_pattern_syntax_span_pair *a, const struct match_pattern_syntax_span_pair *b) {
    return match_pattern_equal(&a->first, &b->first) && syntax_span_equal(a->second, b->second);
}
int match_pattern_syntax_span_pair_compare(const struct match_pattern_syntax_span_pair *a, const struct match_pattern_syntax_span_pair *b) {
    int order = match_pattern_compare(&a->first, &b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct stmt_list_option stmt_list_option_clone(struct stmt_list_option x) {
    struct stmt_list_option copy = x;
    if (copy.some) copy.value = stmt_list_clone(copy.value);
    return copy;
}
bool stmt_list_option_equal(struct stmt_list_option a, struct stmt_list_option b) {
    return a.some == b.some && (!a.some || stmt_list_equal(a.value, b.value));
}
int stmt_list_option_compare(struct stmt_list_option a, struct stmt_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stmt_list_compare(a.value, b.value);
}
struct slice_slice_pair_route_param_kind_ast_map slice_slice_pair_route_param_kind_ast_map_clone(struct slice_slice_pair_route_param_kind_ast_map x) {
    struct slice_slice_pair_route_param_kind_ast_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_route_param_kind_ast_map_equal(struct slice_slice_pair_route_param_kind_ast_map a, struct slice_slice_pair_route_param_kind_ast_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && route_param_kind_ast_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_route_param_kind_ast_map_compare(struct slice_slice_pair_route_param_kind_ast_map a, struct slice_slice_pair_route_param_kind_ast_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = route_param_kind_ast_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_slice_syntax_span_pair_map slice_slice_pair_slice_syntax_span_pair_map_clone(struct slice_slice_pair_slice_syntax_span_pair_map x) {
    struct slice_slice_pair_slice_syntax_span_pair_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_slice_syntax_span_pair_map_equal(struct slice_slice_pair_slice_syntax_span_pair_map a, struct slice_slice_pair_slice_syntax_span_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && slice_syntax_span_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_slice_syntax_span_pair_map_compare(struct slice_slice_pair_slice_syntax_span_pair_map a, struct slice_slice_pair_slice_syntax_span_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_syntax_span_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_bool_map syntax_span_bool_map_clone(struct syntax_span_bool_map x) {
    struct syntax_span_bool_map copy = COPY(x);
    return copy;
}
bool syntax_span_bool_map_equal(struct syntax_span_bool_map a, struct syntax_span_bool_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int syntax_span_bool_map_compare(struct syntax_span_bool_map a, struct syntax_span_bool_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_syntax_span_map_map syntax_span_slice_syntax_span_map_map_clone(struct syntax_span_slice_syntax_span_map_map x) {
    struct syntax_span_slice_syntax_span_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_syntax_span_map_clone(item->value);
    }
    return copy;
}
bool syntax_span_slice_syntax_span_map_map_equal(struct syntax_span_slice_syntax_span_map_map a, struct syntax_span_slice_syntax_span_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && slice_syntax_span_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_syntax_span_map_map_compare(struct syntax_span_slice_syntax_span_map_map a, struct syntax_span_slice_syntax_span_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_syntax_span_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_size_size_expr_ref_triple_list_map u32_size_size_expr_ref_triple_list_map_clone(struct u32_size_size_expr_ref_triple_list_map x) {
    struct u32_size_size_expr_ref_triple_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_size_expr_ref_triple_list_clone(item->value);
    }
    return copy;
}
bool u32_size_size_expr_ref_triple_list_map_equal(struct u32_size_size_expr_ref_triple_list_map a, struct u32_size_size_expr_ref_triple_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && size_size_expr_ref_triple_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_size_size_expr_ref_triple_list_map_compare(struct u32_size_size_expr_ref_triple_list_map a, struct u32_size_size_expr_ref_triple_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = size_size_expr_ref_triple_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_expr_ref_triple_list size_size_expr_ref_triple_list_clone(struct size_size_expr_ref_triple_list x) {
    struct size_size_expr_ref_triple_list copy = COPY(x);
    return copy;
}
bool size_size_expr_ref_triple_list_equal(struct size_size_expr_ref_triple_list a, struct size_size_expr_ref_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_expr_ref_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_size_expr_ref_triple_list_compare(struct size_size_expr_ref_triple_list a, struct size_size_expr_ref_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_expr_ref_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_expr_ref_triple size_size_expr_ref_triple_clone(struct size_size_expr_ref_triple x) {
    return x;
}
bool size_size_expr_ref_triple_equal(struct size_size_expr_ref_triple a, struct size_size_expr_ref_triple b) {
    return a.first == b.first && a.second == b.second && (a.third == b.third || (a.third && b.third && expr_equal(a.third, b.third)));
}
int size_size_expr_ref_triple_compare(struct size_size_expr_ref_triple a, struct size_size_expr_ref_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : expr_compare(a.third, b.third));
}
struct inline_owner_list_option inline_owner_list_option_clone(struct inline_owner_list_option x) {
    struct inline_owner_list_option copy = x;
    if (copy.some) copy.value = inline_owner_list_clone(copy.value);
    return copy;
}
bool inline_owner_list_option_equal(struct inline_owner_list_option a, struct inline_owner_list_option b) {
    return a.some == b.some && (!a.some || inline_owner_list_equal(a.value, b.value));
}
int inline_owner_list_option_compare(struct inline_owner_list_option a, struct inline_owner_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_owner_list_compare(a.value, b.value);
}
struct collection_decl_ref_list collection_decl_ref_list_clone(struct collection_decl_ref_list x) {
    struct collection_decl_ref_list copy = COPY(x);
    return copy;
}
bool collection_decl_ref_list_equal(struct collection_decl_ref_list a, struct collection_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && collection_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int collection_decl_ref_list_compare(struct collection_decl_ref_list a, struct collection_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : collection_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_syntax_span_triple slice_slice_syntax_span_triple_clone(const struct slice_slice_syntax_span_triple *x) {
    return *x;
}
bool slice_slice_syntax_span_triple_equal(const struct slice_slice_syntax_span_triple *a, const struct slice_slice_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int slice_slice_syntax_span_triple_compare(const struct slice_slice_syntax_span_triple *a, const struct slice_slice_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_slice_syntax_span_triple_option slice_slice_syntax_span_triple_option_clone(struct slice_slice_syntax_span_triple_option x) {
    return x;
}
bool slice_slice_syntax_span_triple_option_equal(struct slice_slice_syntax_span_triple_option a, struct slice_slice_syntax_span_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_syntax_span_triple_equal(&a.value, &b.value));
}
int slice_slice_syntax_span_triple_option_compare(struct slice_slice_syntax_span_triple_option a, struct slice_slice_syntax_span_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_syntax_span_triple_compare(&a.value, &b.value);
}
struct bin_op_option bin_op_option_clone(struct bin_op_option x) {
    return x;
}
bool bin_op_option_equal(struct bin_op_option a, struct bin_op_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int bin_op_option_compare(struct bin_op_option a, struct bin_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct refinement_target_scalar_refinement_ref_map refinement_target_scalar_refinement_ref_map_clone(struct refinement_target_scalar_refinement_ref_map x) {
    struct refinement_target_scalar_refinement_ref_map copy = COPY(x);
    return copy;
}
bool refinement_target_scalar_refinement_ref_map_equal(struct refinement_target_scalar_refinement_ref_map a, struct refinement_target_scalar_refinement_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(refinement_target_equal(&a.at[i].key, &b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && scalar_refinement_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int refinement_target_scalar_refinement_ref_map_compare(struct refinement_target_scalar_refinement_ref_map a, struct refinement_target_scalar_refinement_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = refinement_target_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : scalar_refinement_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_scalar_refinement_ref_list_map slice_scalar_refinement_ref_list_map_clone(struct slice_scalar_refinement_ref_list_map x) {
    struct slice_scalar_refinement_ref_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = scalar_refinement_ref_list_clone(item->value);
    }
    return copy;
}
bool slice_scalar_refinement_ref_list_map_equal(struct slice_scalar_refinement_ref_list_map a, struct slice_scalar_refinement_ref_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && scalar_refinement_ref_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_scalar_refinement_ref_list_map_compare(struct slice_scalar_refinement_ref_list_map a, struct slice_scalar_refinement_ref_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = scalar_refinement_ref_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scalar_refinement_ref_list scalar_refinement_ref_list_clone(struct scalar_refinement_ref_list x) {
    struct scalar_refinement_ref_list copy = COPY(x);
    return copy;
}
bool scalar_refinement_ref_list_equal(struct scalar_refinement_ref_list a, struct scalar_refinement_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && scalar_refinement_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int scalar_refinement_ref_list_compare(struct scalar_refinement_ref_list a, struct scalar_refinement_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : scalar_refinement_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_pair_option syntax_span_slice_pair_option_clone(struct syntax_span_slice_pair_option x) {
    return x;
}
bool syntax_span_slice_pair_option_equal(struct syntax_span_slice_pair_option a, struct syntax_span_slice_pair_option b) {
    return a.some == b.some && (!a.some || syntax_span_slice_pair_equal(&a.value, &b.value));
}
int syntax_span_slice_pair_option_compare(struct syntax_span_slice_pair_option a, struct syntax_span_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_slice_pair_compare(&a.value, &b.value);
}
struct slice_slice_pair_scalar_refinement_ref_map slice_slice_pair_scalar_refinement_ref_map_clone(struct slice_slice_pair_scalar_refinement_ref_map x) {
    struct slice_slice_pair_scalar_refinement_ref_map copy = COPY(x);
    return copy;
}
bool slice_slice_pair_scalar_refinement_ref_map_equal(struct slice_slice_pair_scalar_refinement_ref_map a, struct slice_slice_pair_scalar_refinement_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && scalar_refinement_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_slice_pair_scalar_refinement_ref_map_compare(struct slice_slice_pair_scalar_refinement_ref_map a, struct slice_slice_pair_scalar_refinement_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : scalar_refinement_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_scalar_refinement_ref_map slice_scalar_refinement_ref_map_clone(struct slice_scalar_refinement_ref_map x) {
    struct slice_scalar_refinement_ref_map copy = COPY(x);
    return copy;
}
bool slice_scalar_refinement_ref_map_equal(struct slice_scalar_refinement_ref_map a, struct slice_scalar_refinement_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && scalar_refinement_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_scalar_refinement_ref_map_compare(struct slice_scalar_refinement_ref_map a, struct slice_scalar_refinement_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : scalar_refinement_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_pair_syntax_span_map syntax_span_syntax_span_pair_syntax_span_map_clone(struct syntax_span_syntax_span_pair_syntax_span_map x) {
    struct syntax_span_syntax_span_pair_syntax_span_map copy = COPY(x);
    return copy;
}
bool syntax_span_syntax_span_pair_syntax_span_map_equal(struct syntax_span_syntax_span_pair_syntax_span_map a, struct syntax_span_syntax_span_pair_syntax_span_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_syntax_span_pair_equal(&a.at[i].key, &b.at[i].key) && syntax_span_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_syntax_span_pair_syntax_span_map_compare(struct syntax_span_syntax_span_pair_syntax_span_map a, struct syntax_span_syntax_span_pair_syntax_span_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_syntax_span_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = syntax_span_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair_clone(const struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair *x) {
    struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair copy = *x;
    copy.first = syntax_span_slice_map_clone(copy.first);
    copy.second = syntax_span_syntax_span_pair_syntax_span_map_clone(copy.second);
    return copy;
}
bool syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair_equal(const struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair *a, const struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair *b) {
    return syntax_span_slice_map_equal(a->first, b->first) && syntax_span_syntax_span_pair_syntax_span_map_equal(a->second, b->second);
}
int syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair_compare(const struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair *a, const struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair *b) {
    int order = syntax_span_slice_map_compare(a->first, b->first);
    return order ? order : syntax_span_syntax_span_pair_syntax_span_map_compare(a->second, b->second);
}
struct slice_ast_binding_ref_map slice_ast_binding_ref_map_clone(struct slice_ast_binding_ref_map x) {
    struct slice_ast_binding_ref_map copy = COPY(x);
    return copy;
}
bool slice_ast_binding_ref_map_equal(struct slice_ast_binding_ref_map a, struct slice_ast_binding_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && ast_binding_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_ast_binding_ref_map_compare(struct slice_ast_binding_ref_map a, struct slice_ast_binding_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : ast_binding_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_pair_syntax_span_list_set_map syntax_span_syntax_span_pair_syntax_span_list_set_map_clone(struct syntax_span_syntax_span_pair_syntax_span_list_set_map x) {
    struct syntax_span_syntax_span_pair_syntax_span_list_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_list_set_clone(item->value);
    }
    return copy;
}
bool syntax_span_syntax_span_pair_syntax_span_list_set_map_equal(struct syntax_span_syntax_span_pair_syntax_span_list_set_map a, struct syntax_span_syntax_span_pair_syntax_span_list_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_syntax_span_pair_equal(&a.at[i].key, &b.at[i].key) && syntax_span_list_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_syntax_span_pair_syntax_span_list_set_map_compare(struct syntax_span_syntax_span_pair_syntax_span_list_set_map a, struct syntax_span_syntax_span_pair_syntax_span_list_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_syntax_span_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = syntax_span_list_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_list_set syntax_span_list_set_clone(struct syntax_span_list_set x) {
    struct syntax_span_list_set copy = COPY(x);
    EACH (item, copy) *item = syntax_span_list_clone((*item));
    return copy;
}
bool syntax_span_list_set_equal(struct syntax_span_list_set a, struct syntax_span_list_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_span_list_set_compare(struct syntax_span_list_set a, struct syntax_span_list_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_option_map_option slice_expr_option_map_option_clone(struct slice_expr_option_map_option x) {
    struct slice_expr_option_map_option copy = x;
    if (copy.some) copy.value = slice_expr_option_map_clone(copy.value);
    return copy;
}
bool slice_expr_option_map_option_equal(struct slice_expr_option_map_option a, struct slice_expr_option_map_option b) {
    return a.some == b.some && (!a.some || slice_expr_option_map_equal(a.value, b.value));
}
int slice_expr_option_map_option_compare(struct slice_expr_option_map_option a, struct slice_expr_option_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_expr_option_map_compare(a.value, b.value);
}
struct ast_attr_option ast_attr_option_clone(struct ast_attr_option x) {
    struct ast_attr_option copy = x;
    if (copy.some) copy.value = ast_attr_clone(&copy.value);
    return copy;
}
bool ast_attr_option_equal(struct ast_attr_option a, struct ast_attr_option b) {
    return a.some == b.some && (!a.some || ast_attr_equal(&a.value, &b.value));
}
int ast_attr_option_compare(struct ast_attr_option a, struct ast_attr_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_compare(&a.value, &b.value);
}
struct ast_attr_option_option ast_attr_option_option_clone(struct ast_attr_option_option x) {
    struct ast_attr_option_option copy = x;
    if (copy.some) copy.value = ast_attr_option_clone(copy.value);
    return copy;
}
bool ast_attr_option_option_equal(struct ast_attr_option_option a, struct ast_attr_option_option b) {
    return a.some == b.some && (!a.some || ast_attr_option_equal(a.value, b.value));
}
int ast_attr_option_option_compare(struct ast_attr_option_option a, struct ast_attr_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_option_compare(a.value, b.value);
}
struct syntax_span_slice_bool_map_map syntax_span_slice_bool_map_map_clone(struct syntax_span_slice_bool_map_map x) {
    struct syntax_span_slice_bool_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_bool_map_clone(item->value);
    }
    return copy;
}
bool syntax_span_slice_bool_map_map_equal(struct syntax_span_slice_bool_map_map a, struct syntax_span_slice_bool_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && slice_bool_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_bool_map_map_compare(struct syntax_span_slice_bool_map_map a, struct syntax_span_slice_bool_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_bool_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_syntax_span_list_map syntax_span_syntax_span_list_map_clone(struct syntax_span_syntax_span_list_map x) {
    struct syntax_span_syntax_span_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_list_clone(item->value);
    }
    return copy;
}
bool syntax_span_syntax_span_list_map_equal(struct syntax_span_syntax_span_list_map a, struct syntax_span_syntax_span_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && syntax_span_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_syntax_span_list_map_compare(struct syntax_span_syntax_span_list_map a, struct syntax_span_syntax_span_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_syntax_span_pair_map slice_slice_syntax_span_pair_map_clone(struct slice_slice_syntax_span_pair_map x) {
    struct slice_slice_syntax_span_pair_map copy = COPY(x);
    return copy;
}
bool slice_slice_syntax_span_pair_map_equal(struct slice_slice_syntax_span_pair_map a, struct slice_slice_syntax_span_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_syntax_span_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_syntax_span_pair_map_compare(struct slice_slice_syntax_span_pair_map a, struct slice_slice_syntax_span_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_syntax_span_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_ref_slice_list_pair_option_map slice_expr_ref_slice_list_pair_option_map_clone(struct slice_expr_ref_slice_list_pair_option_map x) {
    struct slice_expr_ref_slice_list_pair_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_ref_slice_list_pair_option_clone(item->value);
    }
    return copy;
}
bool slice_expr_ref_slice_list_pair_option_map_equal(struct slice_expr_ref_slice_list_pair_option_map a, struct slice_expr_ref_slice_list_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_ref_slice_list_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_expr_ref_slice_list_pair_option_map_compare(struct slice_expr_ref_slice_list_pair_option_map a, struct slice_expr_ref_slice_list_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_ref_slice_list_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_slice_list_pair expr_ref_slice_list_pair_clone(const struct expr_ref_slice_list_pair *x) {
    struct expr_ref_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool expr_ref_slice_list_pair_equal(const struct expr_ref_slice_list_pair *a, const struct expr_ref_slice_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && slice_list_equal(a->second, b->second);
}
int expr_ref_slice_list_pair_compare(const struct expr_ref_slice_list_pair *a, const struct expr_ref_slice_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : slice_list_compare(a->second, b->second);
}
struct expr_ref_slice_list_pair_option expr_ref_slice_list_pair_option_clone(struct expr_ref_slice_list_pair_option x) {
    struct expr_ref_slice_list_pair_option copy = x;
    if (copy.some) copy.value = expr_ref_slice_list_pair_clone(&copy.value);
    return copy;
}
bool expr_ref_slice_list_pair_option_equal(struct expr_ref_slice_list_pair_option a, struct expr_ref_slice_list_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_slice_list_pair_equal(&a.value, &b.value));
}
int expr_ref_slice_list_pair_option_compare(struct expr_ref_slice_list_pair_option a, struct expr_ref_slice_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_slice_list_pair_compare(&a.value, &b.value);
}
struct ast_component_ref_bool_pair_list ast_component_ref_bool_pair_list_clone(struct ast_component_ref_bool_pair_list x) {
    struct ast_component_ref_bool_pair_list copy = COPY(x);
    return copy;
}
bool ast_component_ref_bool_pair_list_equal(struct ast_component_ref_bool_pair_list a, struct ast_component_ref_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_component_ref_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_component_ref_bool_pair_list_compare(struct ast_component_ref_bool_pair_list a, struct ast_component_ref_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_component_ref_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_component_ref_bool_pair ast_component_ref_bool_pair_clone(struct ast_component_ref_bool_pair x) {
    return x;
}
bool ast_component_ref_bool_pair_equal(struct ast_component_ref_bool_pair a, struct ast_component_ref_bool_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_component_equal(a.first, b.first))) && a.second == b.second;
}
int ast_component_ref_bool_pair_compare(struct ast_component_ref_bool_pair a, struct ast_component_ref_bool_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_component_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct ast_node_ref_list_option ast_node_ref_list_option_clone(struct ast_node_ref_list_option x) {
    struct ast_node_ref_list_option copy = x;
    if (copy.some) copy.value = ast_node_ref_list_clone(copy.value);
    return copy;
}
bool ast_node_ref_list_option_equal(struct ast_node_ref_list_option a, struct ast_node_ref_list_option b) {
    return a.some == b.some && (!a.some || ast_node_ref_list_equal(a.value, b.value));
}
int ast_node_ref_list_option_compare(struct ast_node_ref_list_option a, struct ast_node_ref_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_ref_list_compare(a.value, b.value);
}
struct ast_attr_ref_list ast_attr_ref_list_clone(struct ast_attr_ref_list x) {
    struct ast_attr_ref_list copy = COPY(x);
    return copy;
}
bool ast_attr_ref_list_equal(struct ast_attr_ref_list a, struct ast_attr_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && ast_attr_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int ast_attr_ref_list_compare(struct ast_attr_ref_list a, struct ast_attr_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : ast_attr_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_ast_attr_list_ast_node_list_triple slice_ast_attr_list_ast_node_list_triple_clone(const struct slice_ast_attr_list_ast_node_list_triple *x) {
    struct slice_ast_attr_list_ast_node_list_triple copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    copy.third = ast_node_list_clone(copy.third);
    return copy;
}
bool slice_ast_attr_list_ast_node_list_triple_equal(const struct slice_ast_attr_list_ast_node_list_triple *a, const struct slice_ast_attr_list_ast_node_list_triple *b) {
    return slice_equal(a->first, b->first) && ast_attr_list_equal(a->second, b->second) && ast_node_list_equal(a->third, b->third);
}
int slice_ast_attr_list_ast_node_list_triple_compare(const struct slice_ast_attr_list_ast_node_list_triple *a, const struct slice_ast_attr_list_ast_node_list_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = ast_attr_list_compare(a->second, b->second);
    return order ? order : ast_node_list_compare(a->third, b->third);
}
struct slice_ast_attr_list_ast_node_list_triple_option slice_ast_attr_list_ast_node_list_triple_option_clone(struct slice_ast_attr_list_ast_node_list_triple_option x) {
    struct slice_ast_attr_list_ast_node_list_triple_option copy = x;
    if (copy.some) copy.value = slice_ast_attr_list_ast_node_list_triple_clone(&copy.value);
    return copy;
}
bool slice_ast_attr_list_ast_node_list_triple_option_equal(struct slice_ast_attr_list_ast_node_list_triple_option a, struct slice_ast_attr_list_ast_node_list_triple_option b) {
    return a.some == b.some && (!a.some || slice_ast_attr_list_ast_node_list_triple_equal(&a.value, &b.value));
}
int slice_ast_attr_list_ast_node_list_triple_option_compare(struct slice_ast_attr_list_ast_node_list_triple_option a, struct slice_ast_attr_list_ast_node_list_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_ast_attr_list_ast_node_list_triple_compare(&a.value, &b.value);
}
struct syntax_span_authored_attribute_map syntax_span_authored_attribute_map_clone(struct syntax_span_authored_attribute_map x) {
    struct syntax_span_authored_attribute_map copy = COPY(x);
    return copy;
}
bool syntax_span_authored_attribute_map_equal(struct syntax_span_authored_attribute_map a, struct syntax_span_authored_attribute_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && authored_attribute_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_authored_attribute_map_compare(struct syntax_span_authored_attribute_map a, struct syntax_span_authored_attribute_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = authored_attribute_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_authored_attribute_map_option syntax_span_authored_attribute_map_option_clone(struct syntax_span_authored_attribute_map_option x) {
    struct syntax_span_authored_attribute_map_option copy = x;
    if (copy.some) copy.value = syntax_span_authored_attribute_map_clone(copy.value);
    return copy;
}
bool syntax_span_authored_attribute_map_option_equal(struct syntax_span_authored_attribute_map_option a, struct syntax_span_authored_attribute_map_option b) {
    return a.some == b.some && (!a.some || syntax_span_authored_attribute_map_equal(a.value, b.value));
}
int syntax_span_authored_attribute_map_option_compare(struct syntax_span_authored_attribute_map_option a, struct syntax_span_authored_attribute_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_authored_attribute_map_compare(a.value, b.value);
}
struct slice_slice_pair_field_default_map_option slice_slice_pair_field_default_map_option_clone(struct slice_slice_pair_field_default_map_option x) {
    struct slice_slice_pair_field_default_map_option copy = x;
    if (copy.some) copy.value = slice_slice_pair_field_default_map_clone(copy.value);
    return copy;
}
bool slice_slice_pair_field_default_map_option_equal(struct slice_slice_pair_field_default_map_option a, struct slice_slice_pair_field_default_map_option b) {
    return a.some == b.some && (!a.some || slice_slice_pair_field_default_map_equal(a.value, b.value));
}
int slice_slice_pair_field_default_map_option_compare(struct slice_slice_pair_field_default_map_option a, struct slice_slice_pair_field_default_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_pair_field_default_map_compare(a.value, b.value);
}
struct syntax_span_u32_u32_pair_map syntax_span_u32_u32_pair_map_clone(struct syntax_span_u32_u32_pair_map x) {
    struct syntax_span_u32_u32_pair_map copy = COPY(x);
    return copy;
}
bool syntax_span_u32_u32_pair_map_equal(struct syntax_span_u32_u32_pair_map a, struct syntax_span_u32_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && u32_u32_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_u32_u32_pair_map_compare(struct syntax_span_u32_u32_pair_map a, struct syntax_span_u32_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_u32_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_u32_slice_triple syntax_span_u32_slice_triple_clone(const struct syntax_span_u32_slice_triple *x) {
    return *x;
}
bool syntax_span_u32_slice_triple_equal(const struct syntax_span_u32_slice_triple *a, const struct syntax_span_u32_slice_triple *b) {
    return syntax_span_equal(a->first, b->first) && a->second == b->second && slice_equal(a->third, b->third);
}
int syntax_span_u32_slice_triple_compare(const struct syntax_span_u32_slice_triple *a, const struct syntax_span_u32_slice_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct u32_syntax_span_pair_size_list_map u32_syntax_span_pair_size_list_map_clone(struct u32_syntax_span_pair_size_list_map x) {
    struct u32_syntax_span_pair_size_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_list_clone(item->value);
    }
    return copy;
}
bool u32_syntax_span_pair_size_list_map_equal(struct u32_syntax_span_pair_size_list_map a, struct u32_syntax_span_pair_size_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_syntax_span_pair_equal(a.at[i].key, b.at[i].key) && size_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_syntax_span_pair_size_list_map_compare(struct u32_syntax_span_pair_size_list_map a, struct u32_syntax_span_pair_size_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_syntax_span_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_ast_attr_list_map slice_ast_attr_list_map_clone(struct slice_ast_attr_list_map x) {
    struct slice_ast_attr_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = ast_attr_list_clone(item->value);
    }
    return copy;
}
bool slice_ast_attr_list_map_equal(struct slice_ast_attr_list_map a, struct slice_ast_attr_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && ast_attr_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_ast_attr_list_map_compare(struct slice_ast_attr_list_map a, struct slice_ast_attr_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = ast_attr_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_fn_decl_ref_expr_ref_pair_map slice_fn_decl_ref_expr_ref_pair_map_clone(struct slice_fn_decl_ref_expr_ref_pair_map x) {
    struct slice_fn_decl_ref_expr_ref_pair_map copy = COPY(x);
    return copy;
}
bool slice_fn_decl_ref_expr_ref_pair_map_equal(struct slice_fn_decl_ref_expr_ref_pair_map a, struct slice_fn_decl_ref_expr_ref_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && fn_decl_ref_expr_ref_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_fn_decl_ref_expr_ref_pair_map_compare(struct slice_fn_decl_ref_expr_ref_pair_map a, struct slice_fn_decl_ref_expr_ref_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fn_decl_ref_expr_ref_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fn_decl_ref_expr_ref_pair fn_decl_ref_expr_ref_pair_clone(struct fn_decl_ref_expr_ref_pair x) {
    return x;
}
bool fn_decl_ref_expr_ref_pair_equal(struct fn_decl_ref_expr_ref_pair a, struct fn_decl_ref_expr_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && fn_decl_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && expr_equal(a.second, b.second)));
}
int fn_decl_ref_expr_ref_pair_compare(struct fn_decl_ref_expr_ref_pair a, struct fn_decl_ref_expr_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : fn_decl_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expr_compare(a.second, b.second));
}
struct u32_expr_pair u32_expr_pair_clone(const struct u32_expr_pair *x) {
    struct u32_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool u32_expr_pair_equal(const struct u32_expr_pair *a, const struct u32_expr_pair *b) {
    return a->first == b->first && expr_equal(&a->second, &b->second);
}
int u32_expr_pair_compare(const struct u32_expr_pair *a, const struct u32_expr_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct u32_expr_pair_option u32_expr_pair_option_clone(struct u32_expr_pair_option x) {
    struct u32_expr_pair_option copy = x;
    if (copy.some) copy.value = u32_expr_pair_clone(&copy.value);
    return copy;
}
bool u32_expr_pair_option_equal(struct u32_expr_pair_option a, struct u32_expr_pair_option b) {
    return a.some == b.some && (!a.some || u32_expr_pair_equal(&a.value, &b.value));
}
int u32_expr_pair_option_compare(struct u32_expr_pair_option a, struct u32_expr_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_expr_pair_compare(&a.value, &b.value);
}
struct ast_attr_bool_pair ast_attr_bool_pair_clone(const struct ast_attr_bool_pair *x) {
    struct ast_attr_bool_pair copy = *x;
    copy.first = ast_attr_clone(&copy.first);
    return copy;
}
bool ast_attr_bool_pair_equal(const struct ast_attr_bool_pair *a, const struct ast_attr_bool_pair *b) {
    return ast_attr_equal(&a->first, &b->first) && a->second == b->second;
}
int ast_attr_bool_pair_compare(const struct ast_attr_bool_pair *a, const struct ast_attr_bool_pair *b) {
    int order = ast_attr_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct ast_attr_bool_pair_option ast_attr_bool_pair_option_clone(struct ast_attr_bool_pair_option x) {
    struct ast_attr_bool_pair_option copy = x;
    if (copy.some) copy.value = ast_attr_bool_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_bool_pair_option_equal(struct ast_attr_bool_pair_option a, struct ast_attr_bool_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_bool_pair_equal(&a.value, &b.value));
}
int ast_attr_bool_pair_option_compare(struct ast_attr_bool_pair_option a, struct ast_attr_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_bool_pair_compare(&a.value, &b.value);
}
struct syntax_span_u32_pair_set syntax_span_u32_pair_set_clone(struct syntax_span_u32_pair_set x) {
    struct syntax_span_u32_pair_set copy = COPY(x);
    return copy;
}
bool syntax_span_u32_pair_set_equal(struct syntax_span_u32_pair_set a, struct syntax_span_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_span_u32_pair_set_compare(struct syntax_span_u32_pair_set a, struct syntax_span_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_list_list ast_attr_list_list_clone(struct ast_attr_list_list x) {
    struct ast_attr_list_list copy = COPY(x);
    EACH (item, copy) *item = ast_attr_list_clone((*item));
    return copy;
}
bool ast_attr_list_list_equal(struct ast_attr_list_list a, struct ast_attr_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_attr_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_attr_list_list_compare(struct ast_attr_list_list a, struct ast_attr_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_attr_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_expr_pair expr_expr_pair_clone(const struct expr_expr_pair *x) {
    struct expr_expr_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool expr_expr_pair_equal(const struct expr_expr_pair *a, const struct expr_expr_pair *b) {
    return expr_equal(&a->first, &b->first) && expr_equal(&a->second, &b->second);
}
int expr_expr_pair_compare(const struct expr_expr_pair *a, const struct expr_expr_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct expr_expr_pair_option expr_expr_pair_option_clone(struct expr_expr_pair_option x) {
    struct expr_expr_pair_option copy = x;
    if (copy.some) copy.value = expr_expr_pair_clone(&copy.value);
    return copy;
}
bool expr_expr_pair_option_equal(struct expr_expr_pair_option a, struct expr_expr_pair_option b) {
    return a.some == b.some && (!a.some || expr_expr_pair_equal(&a.value, &b.value));
}
int expr_expr_pair_option_compare(struct expr_expr_pair_option a, struct expr_expr_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_expr_pair_compare(&a.value, &b.value);
}
struct ast_attr_list_option ast_attr_list_option_clone(struct ast_attr_list_option x) {
    struct ast_attr_list_option copy = x;
    if (copy.some) copy.value = ast_attr_list_clone(copy.value);
    return copy;
}
bool ast_attr_list_option_equal(struct ast_attr_list_option a, struct ast_attr_list_option b) {
    return a.some == b.some && (!a.some || ast_attr_list_equal(a.value, b.value));
}
int ast_attr_list_option_compare(struct ast_attr_list_option a, struct ast_attr_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_list_compare(a.value, b.value);
}
struct expr_x3 expr_x3_clone(const struct expr_x3 *x) {
    struct expr_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = expr_clone(&copy.at[i]);
    return copy;
}
bool expr_x3_equal(const struct expr_x3 *a, const struct expr_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(expr_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int expr_x3_compare(const struct expr_x3 *a, const struct expr_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = expr_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_expr_slice_u32_bool_triple_list_pair_option_map slice_expr_slice_u32_bool_triple_list_pair_option_map_clone(struct slice_expr_slice_u32_bool_triple_list_pair_option_map x) {
    struct slice_expr_slice_u32_bool_triple_list_pair_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = expr_slice_u32_bool_triple_list_pair_option_clone(item->value);
    }
    return copy;
}
bool slice_expr_slice_u32_bool_triple_list_pair_option_map_equal(struct slice_expr_slice_u32_bool_triple_list_pair_option_map a, struct slice_expr_slice_u32_bool_triple_list_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_slice_u32_bool_triple_list_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_expr_slice_u32_bool_triple_list_pair_option_map_compare(struct slice_expr_slice_u32_bool_triple_list_pair_option_map a, struct slice_expr_slice_u32_bool_triple_list_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_slice_u32_bool_triple_list_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_slice_u32_bool_triple_list_pair expr_slice_u32_bool_triple_list_pair_clone(const struct expr_slice_u32_bool_triple_list_pair *x) {
    struct expr_slice_u32_bool_triple_list_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = slice_u32_bool_triple_list_clone(copy.second);
    return copy;
}
bool expr_slice_u32_bool_triple_list_pair_equal(const struct expr_slice_u32_bool_triple_list_pair *a, const struct expr_slice_u32_bool_triple_list_pair *b) {
    return expr_equal(&a->first, &b->first) && slice_u32_bool_triple_list_equal(a->second, b->second);
}
int expr_slice_u32_bool_triple_list_pair_compare(const struct expr_slice_u32_bool_triple_list_pair *a, const struct expr_slice_u32_bool_triple_list_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : slice_u32_bool_triple_list_compare(a->second, b->second);
}
struct expr_slice_u32_bool_triple_list_pair_option expr_slice_u32_bool_triple_list_pair_option_clone(struct expr_slice_u32_bool_triple_list_pair_option x) {
    struct expr_slice_u32_bool_triple_list_pair_option copy = x;
    if (copy.some) copy.value = expr_slice_u32_bool_triple_list_pair_clone(&copy.value);
    return copy;
}
bool expr_slice_u32_bool_triple_list_pair_option_equal(struct expr_slice_u32_bool_triple_list_pair_option a, struct expr_slice_u32_bool_triple_list_pair_option b) {
    return a.some == b.some && (!a.some || expr_slice_u32_bool_triple_list_pair_equal(&a.value, &b.value));
}
int expr_slice_u32_bool_triple_list_pair_option_compare(struct expr_slice_u32_bool_triple_list_pair_option a, struct expr_slice_u32_bool_triple_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_slice_u32_bool_triple_list_pair_compare(&a.value, &b.value);
}
struct slice_chrome_decl_ref_map slice_chrome_decl_ref_map_clone(struct slice_chrome_decl_ref_map x) {
    struct slice_chrome_decl_ref_map copy = COPY(x);
    return copy;
}
bool slice_chrome_decl_ref_map_equal(struct slice_chrome_decl_ref_map a, struct slice_chrome_decl_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && chrome_decl_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_chrome_decl_ref_map_compare(struct slice_chrome_decl_ref_map a, struct slice_chrome_decl_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : chrome_decl_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_ast_attr_list_pair slice_ast_attr_list_pair_clone(const struct slice_ast_attr_list_pair *x) {
    struct slice_ast_attr_list_pair copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool slice_ast_attr_list_pair_equal(const struct slice_ast_attr_list_pair *a, const struct slice_ast_attr_list_pair *b) {
    return slice_equal(a->first, b->first) && ast_attr_list_equal(a->second, b->second);
}
int slice_ast_attr_list_pair_compare(const struct slice_ast_attr_list_pair *a, const struct slice_ast_attr_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct slice_ast_attr_list_pair_option slice_ast_attr_list_pair_option_clone(struct slice_ast_attr_list_pair_option x) {
    struct slice_ast_attr_list_pair_option copy = x;
    if (copy.some) copy.value = slice_ast_attr_list_pair_clone(&copy.value);
    return copy;
}
bool slice_ast_attr_list_pair_option_equal(struct slice_ast_attr_list_pair_option a, struct slice_ast_attr_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_ast_attr_list_pair_equal(&a.value, &b.value));
}
int slice_ast_attr_list_pair_option_compare(struct slice_ast_attr_list_pair_option a, struct slice_ast_attr_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_ast_attr_list_pair_compare(&a.value, &b.value);
}
struct slice_expr_expr_triple slice_expr_expr_triple_clone(const struct slice_expr_expr_triple *x) {
    struct slice_expr_expr_triple copy = *x;
    copy.second = expr_clone(&copy.second);
    copy.third = expr_clone(&copy.third);
    return copy;
}
bool slice_expr_expr_triple_equal(const struct slice_expr_expr_triple *a, const struct slice_expr_expr_triple *b) {
    return slice_equal(a->first, b->first) && expr_equal(&a->second, &b->second) && expr_equal(&a->third, &b->third);
}
int slice_expr_expr_triple_compare(const struct slice_expr_expr_triple *a, const struct slice_expr_expr_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = expr_compare(&a->second, &b->second);
    return order ? order : expr_compare(&a->third, &b->third);
}
struct slice_expr_expr_triple_option slice_expr_expr_triple_option_clone(struct slice_expr_expr_triple_option x) {
    struct slice_expr_expr_triple_option copy = x;
    if (copy.some) copy.value = slice_expr_expr_triple_clone(&copy.value);
    return copy;
}
bool slice_expr_expr_triple_option_equal(struct slice_expr_expr_triple_option a, struct slice_expr_expr_triple_option b) {
    return a.some == b.some && (!a.some || slice_expr_expr_triple_equal(&a.value, &b.value));
}
int slice_expr_expr_triple_option_compare(struct slice_expr_expr_triple_option a, struct slice_expr_expr_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_expr_expr_triple_compare(&a.value, &b.value);
}
struct slice_size_ast_component_ref_pair_map slice_size_ast_component_ref_pair_map_clone(struct slice_size_ast_component_ref_pair_map x) {
    struct slice_size_ast_component_ref_pair_map copy = COPY(x);
    return copy;
}
bool slice_size_ast_component_ref_pair_map_equal(struct slice_size_ast_component_ref_pair_map a, struct slice_size_ast_component_ref_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && size_ast_component_ref_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_size_ast_component_ref_pair_map_compare(struct slice_size_ast_component_ref_pair_map a, struct slice_size_ast_component_ref_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = size_ast_component_ref_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_ast_component_ref_pair size_ast_component_ref_pair_clone(struct size_ast_component_ref_pair x) {
    return x;
}
bool size_ast_component_ref_pair_equal(struct size_ast_component_ref_pair a, struct size_ast_component_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && ast_component_equal(a.second, b.second)));
}
int size_ast_component_ref_pair_compare(struct size_ast_component_ref_pair a, struct size_ast_component_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : ast_component_compare(a.second, b.second));
}
struct slice_expr_list_pair slice_expr_list_pair_clone(const struct slice_expr_list_pair *x) {
    struct slice_expr_list_pair copy = *x;
    copy.second = expr_list_clone(copy.second);
    return copy;
}
bool slice_expr_list_pair_equal(const struct slice_expr_list_pair *a, const struct slice_expr_list_pair *b) {
    return slice_equal(a->first, b->first) && expr_list_equal(a->second, b->second);
}
int slice_expr_list_pair_compare(const struct slice_expr_list_pair *a, const struct slice_expr_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : expr_list_compare(a->second, b->second);
}
struct slice_expr_list_pair_option slice_expr_list_pair_option_clone(struct slice_expr_list_pair_option x) {
    struct slice_expr_list_pair_option copy = x;
    if (copy.some) copy.value = slice_expr_list_pair_clone(&copy.value);
    return copy;
}
bool slice_expr_list_pair_option_equal(struct slice_expr_list_pair_option a, struct slice_expr_list_pair_option b) {
    return a.some == b.some && (!a.some || slice_expr_list_pair_equal(&a.value, &b.value));
}
int slice_expr_list_pair_option_compare(struct slice_expr_list_pair_option a, struct slice_expr_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_expr_list_pair_compare(&a.value, &b.value);
}
struct expr_ref_slice_list_pair_list expr_ref_slice_list_pair_list_clone(struct expr_ref_slice_list_pair_list x) {
    struct expr_ref_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_ref_slice_list_pair_clone(item);
    return copy;
}
bool expr_ref_slice_list_pair_list_equal(struct expr_ref_slice_list_pair_list a, struct expr_ref_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_slice_list_pair_list_compare(struct expr_ref_slice_list_pair_list a, struct expr_ref_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_ref_list_list ast_attr_ref_list_list_clone(struct ast_attr_ref_list_list x) {
    struct ast_attr_ref_list_list copy = COPY(x);
    EACH (item, copy) *item = ast_attr_ref_list_clone((*item));
    return copy;
}
bool ast_attr_ref_list_list_equal(struct ast_attr_ref_list_list a, struct ast_attr_ref_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_attr_ref_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_attr_ref_list_list_compare(struct ast_attr_ref_list_list a, struct ast_attr_ref_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_attr_ref_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_list_syntax_span_pair ast_attr_list_syntax_span_pair_clone(const struct ast_attr_list_syntax_span_pair *x) {
    struct ast_attr_list_syntax_span_pair copy = *x;
    copy.first = ast_attr_list_clone(copy.first);
    return copy;
}
bool ast_attr_list_syntax_span_pair_equal(const struct ast_attr_list_syntax_span_pair *a, const struct ast_attr_list_syntax_span_pair *b) {
    return ast_attr_list_equal(a->first, b->first) && syntax_span_equal(a->second, b->second);
}
int ast_attr_list_syntax_span_pair_compare(const struct ast_attr_list_syntax_span_pair *a, const struct ast_attr_list_syntax_span_pair *b) {
    int order = ast_attr_list_compare(a->first, b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct ast_attr_list_syntax_span_pair_option ast_attr_list_syntax_span_pair_option_clone(struct ast_attr_list_syntax_span_pair_option x) {
    struct ast_attr_list_syntax_span_pair_option copy = x;
    if (copy.some) copy.value = ast_attr_list_syntax_span_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_list_syntax_span_pair_option_equal(struct ast_attr_list_syntax_span_pair_option a, struct ast_attr_list_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_list_syntax_span_pair_equal(&a.value, &b.value));
}
int ast_attr_list_syntax_span_pair_option_compare(struct ast_attr_list_syntax_span_pair_option a, struct ast_attr_list_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_list_syntax_span_pair_compare(&a.value, &b.value);
}
struct u16_syntax_span_pair u16_syntax_span_pair_clone(struct u16_syntax_span_pair x) {
    return x;
}
bool u16_syntax_span_pair_equal(struct u16_syntax_span_pair a, struct u16_syntax_span_pair b) {
    return a.first == b.first && syntax_span_equal(a.second, b.second);
}
int u16_syntax_span_pair_compare(struct u16_syntax_span_pair a, struct u16_syntax_span_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : syntax_span_compare(a.second, b.second);
}
struct u16_syntax_span_pair_option u16_syntax_span_pair_option_clone(struct u16_syntax_span_pair_option x) {
    return x;
}
bool u16_syntax_span_pair_option_equal(struct u16_syntax_span_pair_option a, struct u16_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || u16_syntax_span_pair_equal(a.value, b.value));
}
int u16_syntax_span_pair_option_compare(struct u16_syntax_span_pair_option a, struct u16_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u16_syntax_span_pair_compare(a.value, b.value);
}
struct slice_expr_list_syntax_span_triple_option slice_expr_list_syntax_span_triple_option_clone(struct slice_expr_list_syntax_span_triple_option x) {
    struct slice_expr_list_syntax_span_triple_option copy = x;
    if (copy.some) copy.value = slice_expr_list_syntax_span_triple_clone(&copy.value);
    return copy;
}
bool slice_expr_list_syntax_span_triple_option_equal(struct slice_expr_list_syntax_span_triple_option a, struct slice_expr_list_syntax_span_triple_option b) {
    return a.some == b.some && (!a.some || slice_expr_list_syntax_span_triple_equal(&a.value, &b.value));
}
int slice_expr_list_syntax_span_triple_option_compare(struct slice_expr_list_syntax_span_triple_option a, struct slice_expr_list_syntax_span_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_expr_list_syntax_span_triple_compare(&a.value, &b.value);
}
struct ast_node_ref_bool_pair_list ast_node_ref_bool_pair_list_clone(struct ast_node_ref_bool_pair_list x) {
    struct ast_node_ref_bool_pair_list copy = COPY(x);
    return copy;
}
bool ast_node_ref_bool_pair_list_equal(struct ast_node_ref_bool_pair_list a, struct ast_node_ref_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_ref_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_node_ref_bool_pair_list_compare(struct ast_node_ref_bool_pair_list a, struct ast_node_ref_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_ref_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_ref_bool_pair ast_node_ref_bool_pair_clone(struct ast_node_ref_bool_pair x) {
    return x;
}
bool ast_node_ref_bool_pair_equal(struct ast_node_ref_bool_pair a, struct ast_node_ref_bool_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_node_equal(a.first, b.first))) && a.second == b.second;
}
int ast_node_ref_bool_pair_compare(struct ast_node_ref_bool_pair a, struct ast_node_ref_bool_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_node_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct ast_attr_x3 ast_attr_x3_clone(const struct ast_attr_x3 *x) {
    struct ast_attr_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = ast_attr_clone(&copy.at[i]);
    return copy;
}
bool ast_attr_x3_equal(const struct ast_attr_x3 *a, const struct ast_attr_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(ast_attr_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int ast_attr_x3_compare(const struct ast_attr_x3 *a, const struct ast_attr_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = ast_attr_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct expr_ref_x2 expr_ref_x2_clone(const struct expr_ref_x2 *x) {
    return *x;
}
bool expr_ref_x2_equal(const struct expr_ref_x2 *a, const struct expr_ref_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!((a->at[i] == b->at[i] || (a->at[i] && b->at[i] && expr_equal(a->at[i], b->at[i]))))) return false;
    return true;
}
int expr_ref_x2_compare(const struct expr_ref_x2 *a, const struct expr_ref_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (!a->at[i] || !b->at[i] ? !!a->at[i] - !!b->at[i] : expr_compare(a->at[i], b->at[i]));
        if (order) return order;
    }
    return 0;
}
struct expr_ref_x2_option expr_ref_x2_option_clone(struct expr_ref_x2_option x) {
    return x;
}
bool expr_ref_x2_option_equal(struct expr_ref_x2_option a, struct expr_ref_x2_option b) {
    return a.some == b.some && (!a.some || expr_ref_x2_equal(&a.value, &b.value));
}
int expr_ref_x2_option_compare(struct expr_ref_x2_option a, struct expr_ref_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_x2_compare(&a.value, &b.value);
}
struct f64_syntax_span_pair f64_syntax_span_pair_clone(const struct f64_syntax_span_pair *x) {
    return *x;
}
bool f64_syntax_span_pair_equal(const struct f64_syntax_span_pair *a, const struct f64_syntax_span_pair *b) {
    return a->first == b->first && syntax_span_equal(a->second, b->second);
}
int f64_syntax_span_pair_compare(const struct f64_syntax_span_pair *a, const struct f64_syntax_span_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct f64_syntax_span_pair_option f64_syntax_span_pair_option_clone(struct f64_syntax_span_pair_option x) {
    return x;
}
bool f64_syntax_span_pair_option_equal(struct f64_syntax_span_pair_option a, struct f64_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || f64_syntax_span_pair_equal(&a.value, &b.value));
}
int f64_syntax_span_pair_option_compare(struct f64_syntax_span_pair_option a, struct f64_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_syntax_span_pair_compare(&a.value, &b.value);
}
struct ast_node_list_ast_node_list_pair ast_node_list_ast_node_list_pair_clone(const struct ast_node_list_ast_node_list_pair *x) {
    struct ast_node_list_ast_node_list_pair copy = *x;
    copy.first = ast_node_list_clone(copy.first);
    copy.second = ast_node_list_clone(copy.second);
    return copy;
}
bool ast_node_list_ast_node_list_pair_equal(const struct ast_node_list_ast_node_list_pair *a, const struct ast_node_list_ast_node_list_pair *b) {
    return ast_node_list_equal(a->first, b->first) && ast_node_list_equal(a->second, b->second);
}
int ast_node_list_ast_node_list_pair_compare(const struct ast_node_list_ast_node_list_pair *a, const struct ast_node_list_ast_node_list_pair *b) {
    int order = ast_node_list_compare(a->first, b->first);
    return order ? order : ast_node_list_compare(a->second, b->second);
}
struct ast_node_list_ast_node_list_pair_option ast_node_list_ast_node_list_pair_option_clone(struct ast_node_list_ast_node_list_pair_option x) {
    struct ast_node_list_ast_node_list_pair_option copy = x;
    if (copy.some) copy.value = ast_node_list_ast_node_list_pair_clone(&copy.value);
    return copy;
}
bool ast_node_list_ast_node_list_pair_option_equal(struct ast_node_list_ast_node_list_pair_option a, struct ast_node_list_ast_node_list_pair_option b) {
    return a.some == b.some && (!a.some || ast_node_list_ast_node_list_pair_equal(&a.value, &b.value));
}
int ast_node_list_ast_node_list_pair_option_compare(struct ast_node_list_ast_node_list_pair_option a, struct ast_node_list_ast_node_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_list_ast_node_list_pair_compare(&a.value, &b.value);
}
struct ast_node_x2 ast_node_x2_clone(const struct ast_node_x2 *x) {
    struct ast_node_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = ast_node_clone(&copy.at[i]);
    return copy;
}
bool ast_node_x2_equal(const struct ast_node_x2 *a, const struct ast_node_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(ast_node_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int ast_node_x2_compare(const struct ast_node_x2 *a, const struct ast_node_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = ast_node_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct expr_ast_attr_list_syntax_span_triple expr_ast_attr_list_syntax_span_triple_clone(const struct expr_ast_attr_list_syntax_span_triple *x) {
    struct expr_ast_attr_list_syntax_span_triple copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool expr_ast_attr_list_syntax_span_triple_equal(const struct expr_ast_attr_list_syntax_span_triple *a, const struct expr_ast_attr_list_syntax_span_triple *b) {
    return expr_equal(&a->first, &b->first) && ast_attr_list_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int expr_ast_attr_list_syntax_span_triple_compare(const struct expr_ast_attr_list_syntax_span_triple *a, const struct expr_ast_attr_list_syntax_span_triple *b) {
    int order = expr_compare(&a->first, &b->first);
    if (!order) order = ast_attr_list_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct size_ast_attr_pair size_ast_attr_pair_clone(const struct size_ast_attr_pair *x) {
    struct size_ast_attr_pair copy = *x;
    copy.second = ast_attr_clone(&copy.second);
    return copy;
}
bool size_ast_attr_pair_equal(const struct size_ast_attr_pair *a, const struct size_ast_attr_pair *b) {
    return a->first == b->first && ast_attr_equal(&a->second, &b->second);
}
int size_ast_attr_pair_compare(const struct size_ast_attr_pair *a, const struct size_ast_attr_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : ast_attr_compare(&a->second, &b->second);
}
struct size_ast_attr_pair_option size_ast_attr_pair_option_clone(struct size_ast_attr_pair_option x) {
    struct size_ast_attr_pair_option copy = x;
    if (copy.some) copy.value = size_ast_attr_pair_clone(&copy.value);
    return copy;
}
bool size_ast_attr_pair_option_equal(struct size_ast_attr_pair_option a, struct size_ast_attr_pair_option b) {
    return a.some == b.some && (!a.some || size_ast_attr_pair_equal(&a.value, &b.value));
}
int size_ast_attr_pair_option_compare(struct size_ast_attr_pair_option a, struct size_ast_attr_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_ast_attr_pair_compare(&a.value, &b.value);
}
struct size_ast_attr_pair_option_x2 size_ast_attr_pair_option_x2_clone(const struct size_ast_attr_pair_option_x2 *x) {
    struct size_ast_attr_pair_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = size_ast_attr_pair_option_clone(copy.at[i]);
    return copy;
}
bool size_ast_attr_pair_option_x2_equal(const struct size_ast_attr_pair_option_x2 *a, const struct size_ast_attr_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_ast_attr_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_ast_attr_pair_option_x2_compare(const struct size_ast_attr_pair_option_x2 *a, const struct size_ast_attr_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_ast_attr_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ast_attr_list_ast_attr_list_option_pair ast_attr_list_ast_attr_list_option_pair_clone(const struct ast_attr_list_ast_attr_list_option_pair *x) {
    struct ast_attr_list_ast_attr_list_option_pair copy = *x;
    copy.first = ast_attr_list_clone(copy.first);
    copy.second = ast_attr_list_option_clone(copy.second);
    return copy;
}
bool ast_attr_list_ast_attr_list_option_pair_equal(const struct ast_attr_list_ast_attr_list_option_pair *a, const struct ast_attr_list_ast_attr_list_option_pair *b) {
    return ast_attr_list_equal(a->first, b->first) && ast_attr_list_option_equal(a->second, b->second);
}
int ast_attr_list_ast_attr_list_option_pair_compare(const struct ast_attr_list_ast_attr_list_option_pair *a, const struct ast_attr_list_ast_attr_list_option_pair *b) {
    int order = ast_attr_list_compare(a->first, b->first);
    return order ? order : ast_attr_list_option_compare(a->second, b->second);
}
struct fn_decl_ref_expr_ref_pair_option fn_decl_ref_expr_ref_pair_option_clone(struct fn_decl_ref_expr_ref_pair_option x) {
    return x;
}
bool fn_decl_ref_expr_ref_pair_option_equal(struct fn_decl_ref_expr_ref_pair_option a, struct fn_decl_ref_expr_ref_pair_option b) {
    return a.some == b.some && (!a.some || fn_decl_ref_expr_ref_pair_equal(a.value, b.value));
}
int fn_decl_ref_expr_ref_pair_option_compare(struct fn_decl_ref_expr_ref_pair_option a, struct fn_decl_ref_expr_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fn_decl_ref_expr_ref_pair_compare(a.value, b.value);
}
struct slice_expr_ref_pair_list slice_expr_ref_pair_list_clone(struct slice_expr_ref_pair_list x) {
    struct slice_expr_ref_pair_list copy = COPY(x);
    return copy;
}
bool slice_expr_ref_pair_list_equal(struct slice_expr_ref_pair_list a, struct slice_expr_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_expr_ref_pair_list_compare(struct slice_expr_ref_pair_list a, struct slice_expr_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_ref_pair slice_expr_ref_pair_clone(struct slice_expr_ref_pair x) {
    return x;
}
bool slice_expr_ref_pair_equal(struct slice_expr_ref_pair a, struct slice_expr_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && expr_equal(a.second, b.second)));
}
int slice_expr_ref_pair_compare(struct slice_expr_ref_pair a, struct slice_expr_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expr_compare(a.second, b.second));
}
struct ast_attr_list_ast_node_list_pair ast_attr_list_ast_node_list_pair_clone(const struct ast_attr_list_ast_node_list_pair *x) {
    struct ast_attr_list_ast_node_list_pair copy = *x;
    copy.first = ast_attr_list_clone(copy.first);
    copy.second = ast_node_list_clone(copy.second);
    return copy;
}
bool ast_attr_list_ast_node_list_pair_equal(const struct ast_attr_list_ast_node_list_pair *a, const struct ast_attr_list_ast_node_list_pair *b) {
    return ast_attr_list_equal(a->first, b->first) && ast_node_list_equal(a->second, b->second);
}
int ast_attr_list_ast_node_list_pair_compare(const struct ast_attr_list_ast_node_list_pair *a, const struct ast_attr_list_ast_node_list_pair *b) {
    int order = ast_attr_list_compare(a->first, b->first);
    return order ? order : ast_node_list_compare(a->second, b->second);
}
struct ast_attr_list_ast_node_list_pair_option ast_attr_list_ast_node_list_pair_option_clone(struct ast_attr_list_ast_node_list_pair_option x) {
    struct ast_attr_list_ast_node_list_pair_option copy = x;
    if (copy.some) copy.value = ast_attr_list_ast_node_list_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_list_ast_node_list_pair_option_equal(struct ast_attr_list_ast_node_list_pair_option a, struct ast_attr_list_ast_node_list_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_list_ast_node_list_pair_equal(&a.value, &b.value));
}
int ast_attr_list_ast_node_list_pair_option_compare(struct ast_attr_list_ast_node_list_pair_option a, struct ast_attr_list_ast_node_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_list_ast_node_list_pair_compare(&a.value, &b.value);
}
struct ast_attr_list_option_slice_list_pair ast_attr_list_option_slice_list_pair_clone(const struct ast_attr_list_option_slice_list_pair *x) {
    struct ast_attr_list_option_slice_list_pair copy = *x;
    copy.first = ast_attr_list_option_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool ast_attr_list_option_slice_list_pair_equal(const struct ast_attr_list_option_slice_list_pair *a, const struct ast_attr_list_option_slice_list_pair *b) {
    return ast_attr_list_option_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int ast_attr_list_option_slice_list_pair_compare(const struct ast_attr_list_option_slice_list_pair *a, const struct ast_attr_list_option_slice_list_pair *b) {
    int order = ast_attr_list_option_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct syntax_span_slice_list_pair_list syntax_span_slice_list_pair_list_clone(struct syntax_span_slice_list_pair_list x) {
    struct syntax_span_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = syntax_span_slice_list_pair_clone(item);
    return copy;
}
bool syntax_span_slice_list_pair_list_equal(struct syntax_span_slice_list_pair_list a, struct syntax_span_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_slice_list_pair_list_compare(struct syntax_span_slice_list_pair_list a, struct syntax_span_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_list_pair syntax_span_slice_list_pair_clone(const struct syntax_span_slice_list_pair *x) {
    struct syntax_span_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool syntax_span_slice_list_pair_equal(const struct syntax_span_slice_list_pair *a, const struct syntax_span_slice_list_pair *b) {
    return syntax_span_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int syntax_span_slice_list_pair_compare(const struct syntax_span_slice_list_pair *a, const struct syntax_span_slice_list_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct ast_attr_syntax_span_slice_list_pair_list_pair ast_attr_syntax_span_slice_list_pair_list_pair_clone(const struct ast_attr_syntax_span_slice_list_pair_list_pair *x) {
    struct ast_attr_syntax_span_slice_list_pair_list_pair copy = *x;
    copy.first = ast_attr_clone(&copy.first);
    copy.second = syntax_span_slice_list_pair_list_clone(copy.second);
    return copy;
}
bool ast_attr_syntax_span_slice_list_pair_list_pair_equal(const struct ast_attr_syntax_span_slice_list_pair_list_pair *a, const struct ast_attr_syntax_span_slice_list_pair_list_pair *b) {
    return ast_attr_equal(&a->first, &b->first) && syntax_span_slice_list_pair_list_equal(a->second, b->second);
}
int ast_attr_syntax_span_slice_list_pair_list_pair_compare(const struct ast_attr_syntax_span_slice_list_pair_list_pair *a, const struct ast_attr_syntax_span_slice_list_pair_list_pair *b) {
    int order = ast_attr_compare(&a->first, &b->first);
    return order ? order : syntax_span_slice_list_pair_list_compare(a->second, b->second);
}
struct ast_attr_syntax_span_slice_list_pair_list_pair_option ast_attr_syntax_span_slice_list_pair_list_pair_option_clone(struct ast_attr_syntax_span_slice_list_pair_list_pair_option x) {
    struct ast_attr_syntax_span_slice_list_pair_list_pair_option copy = x;
    if (copy.some) copy.value = ast_attr_syntax_span_slice_list_pair_list_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_syntax_span_slice_list_pair_list_pair_option_equal(struct ast_attr_syntax_span_slice_list_pair_list_pair_option a, struct ast_attr_syntax_span_slice_list_pair_list_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_syntax_span_slice_list_pair_list_pair_equal(&a.value, &b.value));
}
int ast_attr_syntax_span_slice_list_pair_list_pair_option_compare(struct ast_attr_syntax_span_slice_list_pair_list_pair_option a, struct ast_attr_syntax_span_slice_list_pair_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_syntax_span_slice_list_pair_list_pair_compare(&a.value, &b.value);
}
struct ast_attr_list_ast_attr_list_pair_option ast_attr_list_ast_attr_list_pair_option_clone(struct ast_attr_list_ast_attr_list_pair_option x) {
    struct ast_attr_list_ast_attr_list_pair_option copy = x;
    if (copy.some) copy.value = ast_attr_list_ast_attr_list_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_list_ast_attr_list_pair_option_equal(struct ast_attr_list_ast_attr_list_pair_option a, struct ast_attr_list_ast_attr_list_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_list_ast_attr_list_pair_equal(&a.value, &b.value));
}
int ast_attr_list_ast_attr_list_pair_option_compare(struct ast_attr_list_ast_attr_list_pair_option a, struct ast_attr_list_ast_attr_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_list_ast_attr_list_pair_compare(&a.value, &b.value);
}
struct expr_bool_pair expr_bool_pair_clone(const struct expr_bool_pair *x) {
    struct expr_bool_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    return copy;
}
bool expr_bool_pair_equal(const struct expr_bool_pair *a, const struct expr_bool_pair *b) {
    return expr_equal(&a->first, &b->first) && a->second == b->second;
}
int expr_bool_pair_compare(const struct expr_bool_pair *a, const struct expr_bool_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct expr_bool_pair_option expr_bool_pair_option_clone(struct expr_bool_pair_option x) {
    struct expr_bool_pair_option copy = x;
    if (copy.some) copy.value = expr_bool_pair_clone(&copy.value);
    return copy;
}
bool expr_bool_pair_option_equal(struct expr_bool_pair_option a, struct expr_bool_pair_option b) {
    return a.some == b.some && (!a.some || expr_bool_pair_equal(&a.value, &b.value));
}
int expr_bool_pair_option_compare(struct expr_bool_pair_option a, struct expr_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_bool_pair_compare(&a.value, &b.value);
}
struct expr_list_bool_pair expr_list_bool_pair_clone(const struct expr_list_bool_pair *x) {
    struct expr_list_bool_pair copy = *x;
    copy.first = expr_list_clone(copy.first);
    return copy;
}
bool expr_list_bool_pair_equal(const struct expr_list_bool_pair *a, const struct expr_list_bool_pair *b) {
    return expr_list_equal(a->first, b->first) && a->second == b->second;
}
int expr_list_bool_pair_compare(const struct expr_list_bool_pair *a, const struct expr_list_bool_pair *b) {
    int order = expr_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct expr_x2 expr_x2_clone(const struct expr_x2 *x) {
    struct expr_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = expr_clone(&copy.at[i]);
    return copy;
}
bool expr_x2_equal(const struct expr_x2 *a, const struct expr_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(expr_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int expr_x2_compare(const struct expr_x2 *a, const struct expr_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = expr_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_syntax_span_pair_list_option slice_syntax_span_pair_list_option_clone(struct slice_syntax_span_pair_list_option x) {
    struct slice_syntax_span_pair_list_option copy = x;
    if (copy.some) copy.value = slice_syntax_span_pair_list_clone(copy.value);
    return copy;
}
bool slice_syntax_span_pair_list_option_equal(struct slice_syntax_span_pair_list_option a, struct slice_syntax_span_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_pair_list_equal(a.value, b.value));
}
int slice_syntax_span_pair_list_option_compare(struct slice_syntax_span_pair_list_option a, struct slice_syntax_span_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_pair_list_compare(a.value, b.value);
}
struct expr_list_option expr_list_option_clone(struct expr_list_option x) {
    struct expr_list_option copy = x;
    if (copy.some) copy.value = expr_list_clone(copy.value);
    return copy;
}
bool expr_list_option_equal(struct expr_list_option a, struct expr_list_option b) {
    return a.some == b.some && (!a.some || expr_list_equal(a.value, b.value));
}
int expr_list_option_compare(struct expr_list_option a, struct expr_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_list_compare(a.value, b.value);
}
struct expr_size_pair expr_size_pair_clone(const struct expr_size_pair *x) {
    struct expr_size_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    return copy;
}
bool expr_size_pair_equal(const struct expr_size_pair *a, const struct expr_size_pair *b) {
    return expr_equal(&a->first, &b->first) && a->second == b->second;
}
int expr_size_pair_compare(const struct expr_size_pair *a, const struct expr_size_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct expr_size_pair_option expr_size_pair_option_clone(struct expr_size_pair_option x) {
    struct expr_size_pair_option copy = x;
    if (copy.some) copy.value = expr_size_pair_clone(&copy.value);
    return copy;
}
bool expr_size_pair_option_equal(struct expr_size_pair_option a, struct expr_size_pair_option b) {
    return a.some == b.some && (!a.some || expr_size_pair_equal(&a.value, &b.value));
}
int expr_size_pair_option_compare(struct expr_size_pair_option a, struct expr_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_size_pair_compare(&a.value, &b.value);
}
struct expr_option_expr_pair_list expr_option_expr_pair_list_clone(struct expr_option_expr_pair_list x) {
    struct expr_option_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_option_expr_pair_clone(item);
    return copy;
}
bool expr_option_expr_pair_list_equal(struct expr_option_expr_pair_list a, struct expr_option_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_option_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_option_expr_pair_list_compare(struct expr_option_expr_pair_list a, struct expr_option_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_option_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_option_expr_pair expr_option_expr_pair_clone(const struct expr_option_expr_pair *x) {
    struct expr_option_expr_pair copy = *x;
    copy.first = expr_option_clone(copy.first);
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool expr_option_expr_pair_equal(const struct expr_option_expr_pair *a, const struct expr_option_expr_pair *b) {
    return expr_option_equal(a->first, b->first) && expr_equal(&a->second, &b->second);
}
int expr_option_expr_pair_compare(const struct expr_option_expr_pair *a, const struct expr_option_expr_pair *b) {
    int order = expr_option_compare(a->first, b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct expr_ref_option expr_ref_option_clone(struct expr_ref_option x) {
    return x;
}
bool expr_ref_option_equal(struct expr_ref_option a, struct expr_ref_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && expr_equal(a.value, b.value))));
}
int expr_ref_option_compare(struct expr_ref_option a, struct expr_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : expr_compare(a.value, b.value));
}
struct ast_node_ast_attr_list_pair ast_node_ast_attr_list_pair_clone(const struct ast_node_ast_attr_list_pair *x) {
    struct ast_node_ast_attr_list_pair copy = *x;
    copy.first = ast_node_clone(&copy.first);
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool ast_node_ast_attr_list_pair_equal(const struct ast_node_ast_attr_list_pair *a, const struct ast_node_ast_attr_list_pair *b) {
    return ast_node_equal(&a->first, &b->first) && ast_attr_list_equal(a->second, b->second);
}
int ast_node_ast_attr_list_pair_compare(const struct ast_node_ast_attr_list_pair *a, const struct ast_node_ast_attr_list_pair *b) {
    int order = ast_node_compare(&a->first, &b->first);
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct syntax_span_slice_pair_set syntax_span_slice_pair_set_clone(struct syntax_span_slice_pair_set x) {
    struct syntax_span_slice_pair_set copy = COPY(x);
    return copy;
}
bool syntax_span_slice_pair_set_equal(struct syntax_span_slice_pair_set a, struct syntax_span_slice_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_slice_pair_set_compare(struct syntax_span_slice_pair_set a, struct syntax_span_slice_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_bool_option_map syntax_span_bool_option_map_clone(struct syntax_span_bool_option_map x) {
    struct syntax_span_bool_option_map copy = COPY(x);
    return copy;
}
bool syntax_span_bool_option_map_equal(struct syntax_span_bool_option_map a, struct syntax_span_bool_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && bool_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_bool_option_map_compare(struct syntax_span_bool_option_map a, struct syntax_span_bool_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = bool_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_decl_ref_list style_decl_ref_list_clone(struct style_decl_ref_list x) {
    struct style_decl_ref_list copy = COPY(x);
    return copy;
}
bool style_decl_ref_list_equal(struct style_decl_ref_list a, struct style_decl_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && style_decl_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int style_decl_ref_list_compare(struct style_decl_ref_list a, struct style_decl_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : style_decl_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_option_option syntax_span_option_option_clone(struct syntax_span_option_option x) {
    return x;
}
bool syntax_span_option_option_equal(struct syntax_span_option_option a, struct syntax_span_option_option b) {
    return a.some == b.some && (!a.some || syntax_span_option_equal(a.value, b.value));
}
int syntax_span_option_option_compare(struct syntax_span_option_option a, struct syntax_span_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_option_compare(a.value, b.value);
}
struct syntax_span_slice_bool_triple syntax_span_slice_bool_triple_clone(const struct syntax_span_slice_bool_triple *x) {
    return *x;
}
bool syntax_span_slice_bool_triple_equal(const struct syntax_span_slice_bool_triple *a, const struct syntax_span_slice_bool_triple *b) {
    return syntax_span_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third;
}
int syntax_span_slice_bool_triple_compare(const struct syntax_span_slice_bool_triple *a, const struct syntax_span_slice_bool_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct syntax_span_slice_bool_triple_option syntax_span_slice_bool_triple_option_clone(struct syntax_span_slice_bool_triple_option x) {
    return x;
}
bool syntax_span_slice_bool_triple_option_equal(struct syntax_span_slice_bool_triple_option a, struct syntax_span_slice_bool_triple_option b) {
    return a.some == b.some && (!a.some || syntax_span_slice_bool_triple_equal(&a.value, &b.value));
}
int syntax_span_slice_bool_triple_option_compare(struct syntax_span_slice_bool_triple_option a, struct syntax_span_slice_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_slice_bool_triple_compare(&a.value, &b.value);
}
struct slice_ast_node_ref_pair_list slice_ast_node_ref_pair_list_clone(struct slice_ast_node_ref_pair_list x) {
    struct slice_ast_node_ref_pair_list copy = COPY(x);
    return copy;
}
bool slice_ast_node_ref_pair_list_equal(struct slice_ast_node_ref_pair_list a, struct slice_ast_node_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_ast_node_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_ast_node_ref_pair_list_compare(struct slice_ast_node_ref_pair_list a, struct slice_ast_node_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_ast_node_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_ast_node_ref_pair slice_ast_node_ref_pair_clone(struct slice_ast_node_ref_pair x) {
    return x;
}
bool slice_ast_node_ref_pair_equal(struct slice_ast_node_ref_pair a, struct slice_ast_node_ref_pair b) {
    return slice_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && ast_node_equal(a.second, b.second)));
}
int slice_ast_node_ref_pair_compare(struct slice_ast_node_ref_pair a, struct slice_ast_node_ref_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : ast_node_compare(a.second, b.second));
}
struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_clone(struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map x) {
    struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map copy = COPY(x);
    return copy;
}
bool u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_equal(struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map a, struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_triple_equal(a.at[i].key, b.at[i].key) && ast_attr_ref_slice_option_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_compare(struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map a, struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_triple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = ast_attr_ref_slice_option_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_ref_slice_option_pair ast_attr_ref_slice_option_pair_clone(struct ast_attr_ref_slice_option_pair x) {
    return x;
}
bool ast_attr_ref_slice_option_pair_equal(struct ast_attr_ref_slice_option_pair a, struct ast_attr_ref_slice_option_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_attr_equal(a.first, b.first))) && slice_option_equal(a.second, b.second);
}
int ast_attr_ref_slice_option_pair_compare(struct ast_attr_ref_slice_option_pair a, struct ast_attr_ref_slice_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_attr_compare(a.first, b.first));
    return order ? order : slice_option_compare(a.second, b.second);
}
struct ast_component_ref_style_decl_list_pair ast_component_ref_style_decl_list_pair_clone(const struct ast_component_ref_style_decl_list_pair *x) {
    struct ast_component_ref_style_decl_list_pair copy = *x;
    copy.second = style_decl_list_clone(copy.second);
    return copy;
}
bool ast_component_ref_style_decl_list_pair_equal(const struct ast_component_ref_style_decl_list_pair *a, const struct ast_component_ref_style_decl_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_component_equal(a->first, b->first))) && style_decl_list_equal(a->second, b->second);
}
int ast_component_ref_style_decl_list_pair_compare(const struct ast_component_ref_style_decl_list_pair *a, const struct ast_component_ref_style_decl_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_component_compare(a->first, b->first));
    return order ? order : style_decl_list_compare(a->second, b->second);
}
struct ast_attr_list_ast_node_list_pair_slice_result ast_attr_list_ast_node_list_pair_slice_result_clone(const struct ast_attr_list_ast_node_list_pair_slice_result *x) {
    struct ast_attr_list_ast_node_list_pair_slice_result copy = *x;
    if (copy.ok) copy.value = ast_attr_list_ast_node_list_pair_clone(&copy.value);
    return copy;
}
bool ast_attr_list_ast_node_list_pair_slice_result_equal(const struct ast_attr_list_ast_node_list_pair_slice_result *a, const struct ast_attr_list_ast_node_list_pair_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_attr_list_ast_node_list_pair_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int ast_attr_list_ast_node_list_pair_slice_result_compare(const struct ast_attr_list_ast_node_list_pair_slice_result *a, const struct ast_attr_list_ast_node_list_pair_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_attr_list_ast_node_list_pair_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct syntax_span_expr_pair_list syntax_span_expr_pair_list_clone(struct syntax_span_expr_pair_list x) {
    struct syntax_span_expr_pair_list copy = COPY(x);
    EACH (item, copy) *item = syntax_span_expr_pair_clone(item);
    return copy;
}
bool syntax_span_expr_pair_list_equal(struct syntax_span_expr_pair_list a, struct syntax_span_expr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_expr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_expr_pair_list_compare(struct syntax_span_expr_pair_list a, struct syntax_span_expr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_expr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_expr_pair syntax_span_expr_pair_clone(const struct syntax_span_expr_pair *x) {
    struct syntax_span_expr_pair copy = *x;
    copy.second = expr_clone(&copy.second);
    return copy;
}
bool syntax_span_expr_pair_equal(const struct syntax_span_expr_pair *a, const struct syntax_span_expr_pair *b) {
    return syntax_span_equal(a->first, b->first) && expr_equal(&a->second, &b->second);
}
int syntax_span_expr_pair_compare(const struct syntax_span_expr_pair *a, const struct syntax_span_expr_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : expr_compare(&a->second, &b->second);
}
struct expr_ref_ast_node_list_pair expr_ref_ast_node_list_pair_clone(const struct expr_ref_ast_node_list_pair *x) {
    struct expr_ref_ast_node_list_pair copy = *x;
    copy.second = ast_node_list_clone(copy.second);
    return copy;
}
bool expr_ref_ast_node_list_pair_equal(const struct expr_ref_ast_node_list_pair *a, const struct expr_ref_ast_node_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && ast_node_list_equal(a->second, b->second);
}
int expr_ref_ast_node_list_pair_compare(const struct expr_ref_ast_node_list_pair *a, const struct expr_ref_ast_node_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : ast_node_list_compare(a->second, b->second);
}
struct expr_ref_ast_node_list_pair_option expr_ref_ast_node_list_pair_option_clone(struct expr_ref_ast_node_list_pair_option x) {
    struct expr_ref_ast_node_list_pair_option copy = x;
    if (copy.some) copy.value = expr_ref_ast_node_list_pair_clone(&copy.value);
    return copy;
}
bool expr_ref_ast_node_list_pair_option_equal(struct expr_ref_ast_node_list_pair_option a, struct expr_ref_ast_node_list_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_ast_node_list_pair_equal(&a.value, &b.value));
}
int expr_ref_ast_node_list_pair_option_compare(struct expr_ref_ast_node_list_pair_option a, struct expr_ref_ast_node_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_ast_node_list_pair_compare(&a.value, &b.value);
}
struct expr_ref_ast_node_list_pair_list expr_ref_ast_node_list_pair_list_clone(struct expr_ref_ast_node_list_pair_list x) {
    struct expr_ref_ast_node_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_ref_ast_node_list_pair_clone(item);
    return copy;
}
bool expr_ref_ast_node_list_pair_list_equal(struct expr_ref_ast_node_list_pair_list a, struct expr_ref_ast_node_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_ast_node_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_ast_node_list_pair_list_compare(struct expr_ref_ast_node_list_pair_list a, struct expr_ref_ast_node_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_ast_node_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_bool_triple_list syntax_span_slice_bool_triple_list_clone(struct syntax_span_slice_bool_triple_list x) {
    struct syntax_span_slice_bool_triple_list copy = COPY(x);
    return copy;
}
bool syntax_span_slice_bool_triple_list_equal(struct syntax_span_slice_bool_triple_list a, struct syntax_span_slice_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_bool_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_slice_bool_triple_list_compare(struct syntax_span_slice_bool_triple_list a, struct syntax_span_slice_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_bool_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_stmt_list_stmt_list_triple_list expr_ref_stmt_list_stmt_list_triple_list_clone(struct expr_ref_stmt_list_stmt_list_triple_list x) {
    struct expr_ref_stmt_list_stmt_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = expr_ref_stmt_list_stmt_list_triple_clone(item);
    return copy;
}
bool expr_ref_stmt_list_stmt_list_triple_list_equal(struct expr_ref_stmt_list_stmt_list_triple_list a, struct expr_ref_stmt_list_stmt_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_stmt_list_stmt_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_stmt_list_stmt_list_triple_list_compare(struct expr_ref_stmt_list_stmt_list_triple_list a, struct expr_ref_stmt_list_stmt_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_stmt_list_stmt_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_stmt_list_stmt_list_triple expr_ref_stmt_list_stmt_list_triple_clone(const struct expr_ref_stmt_list_stmt_list_triple *x) {
    struct expr_ref_stmt_list_stmt_list_triple copy = *x;
    copy.second = stmt_list_clone(copy.second);
    copy.third = stmt_list_clone(copy.third);
    return copy;
}
bool expr_ref_stmt_list_stmt_list_triple_equal(const struct expr_ref_stmt_list_stmt_list_triple *a, const struct expr_ref_stmt_list_stmt_list_triple *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && stmt_list_equal(a->second, b->second) && stmt_list_equal(a->third, b->third);
}
int expr_ref_stmt_list_stmt_list_triple_compare(const struct expr_ref_stmt_list_stmt_list_triple *a, const struct expr_ref_stmt_list_stmt_list_triple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    if (!order) order = stmt_list_compare(a->second, b->second);
    return order ? order : stmt_list_compare(a->third, b->third);
}
struct expr_ref_set expr_ref_set_clone(struct expr_ref_set x) {
    struct expr_ref_set copy = COPY(x);
    return copy;
}
bool expr_ref_set_equal(struct expr_ref_set a, struct expr_ref_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && expr_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int expr_ref_set_compare(struct expr_ref_set a, struct expr_ref_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : expr_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_slice_triple_set syntax_span_slice_slice_triple_set_clone(struct syntax_span_slice_slice_triple_set x) {
    struct syntax_span_slice_slice_triple_set copy = COPY(x);
    return copy;
}
bool syntax_span_slice_slice_triple_set_equal(struct syntax_span_slice_slice_triple_set a, struct syntax_span_slice_slice_triple_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_slice_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_slice_slice_triple_set_compare(struct syntax_span_slice_slice_triple_set a, struct syntax_span_slice_slice_triple_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_slice_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_slice_slice_triple syntax_span_slice_slice_triple_clone(const struct syntax_span_slice_slice_triple *x) {
    return *x;
}
bool syntax_span_slice_slice_triple_equal(const struct syntax_span_slice_slice_triple *a, const struct syntax_span_slice_slice_triple *b) {
    return syntax_span_equal(a->first, b->first) && slice_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int syntax_span_slice_slice_triple_compare(const struct syntax_span_slice_slice_triple *a, const struct syntax_span_slice_slice_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct ast_attr_ref_list_option ast_attr_ref_list_option_clone(struct ast_attr_ref_list_option x) {
    struct ast_attr_ref_list_option copy = x;
    if (copy.some) copy.value = ast_attr_ref_list_clone(copy.value);
    return copy;
}
bool ast_attr_ref_list_option_equal(struct ast_attr_ref_list_option a, struct ast_attr_ref_list_option b) {
    return a.some == b.some && (!a.some || ast_attr_ref_list_equal(a.value, b.value));
}
int ast_attr_ref_list_option_compare(struct ast_attr_ref_list_option a, struct ast_attr_ref_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_ref_list_compare(a.value, b.value);
}
struct slice_syntax_span_bool_pair_option_map slice_syntax_span_bool_pair_option_map_clone(struct slice_syntax_span_bool_pair_option_map x) {
    struct slice_syntax_span_bool_pair_option_map copy = COPY(x);
    return copy;
}
bool slice_syntax_span_bool_pair_option_map_equal(struct slice_syntax_span_bool_pair_option_map a, struct slice_syntax_span_bool_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_bool_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_bool_pair_option_map_compare(struct slice_syntax_span_bool_pair_option_map a, struct slice_syntax_span_bool_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_bool_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_bool_pair_option syntax_span_bool_pair_option_clone(struct syntax_span_bool_pair_option x) {
    return x;
}
bool syntax_span_bool_pair_option_equal(struct syntax_span_bool_pair_option a, struct syntax_span_bool_pair_option b) {
    return a.some == b.some && (!a.some || syntax_span_bool_pair_equal(a.value, b.value));
}
int syntax_span_bool_pair_option_compare(struct syntax_span_bool_pair_option a, struct syntax_span_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_bool_pair_compare(a.value, b.value);
}
struct slice_ast_attr_list_syntax_span_triple slice_ast_attr_list_syntax_span_triple_clone(const struct slice_ast_attr_list_syntax_span_triple *x) {
    struct slice_ast_attr_list_syntax_span_triple copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool slice_ast_attr_list_syntax_span_triple_equal(const struct slice_ast_attr_list_syntax_span_triple *a, const struct slice_ast_attr_list_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && ast_attr_list_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int slice_ast_attr_list_syntax_span_triple_compare(const struct slice_ast_attr_list_syntax_span_triple *a, const struct slice_ast_attr_list_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = ast_attr_list_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_u8_pair_syntax_span_slice_bool_triple_option_map slice_u8_pair_syntax_span_slice_bool_triple_option_map_clone(struct slice_u8_pair_syntax_span_slice_bool_triple_option_map x) {
    struct slice_u8_pair_syntax_span_slice_bool_triple_option_map copy = COPY(x);
    return copy;
}
bool slice_u8_pair_syntax_span_slice_bool_triple_option_map_equal(struct slice_u8_pair_syntax_span_slice_bool_triple_option_map a, struct slice_u8_pair_syntax_span_slice_bool_triple_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_u8_pair_equal(a.at[i].key, b.at[i].key) && syntax_span_slice_bool_triple_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_u8_pair_syntax_span_slice_bool_triple_option_map_compare(struct slice_u8_pair_syntax_span_slice_bool_triple_option_map a, struct slice_u8_pair_syntax_span_slice_bool_triple_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_u8_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_slice_bool_triple_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_syntax_span_slice_triple_list u8_syntax_span_slice_triple_list_clone(struct u8_syntax_span_slice_triple_list x) {
    struct u8_syntax_span_slice_triple_list copy = COPY(x);
    return copy;
}
bool u8_syntax_span_slice_triple_list_equal(struct u8_syntax_span_slice_triple_list a, struct u8_syntax_span_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_syntax_span_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u8_syntax_span_slice_triple_list_compare(struct u8_syntax_span_slice_triple_list a, struct u8_syntax_span_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_syntax_span_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_syntax_span_slice_triple u8_syntax_span_slice_triple_clone(const struct u8_syntax_span_slice_triple *x) {
    return *x;
}
bool u8_syntax_span_slice_triple_equal(const struct u8_syntax_span_slice_triple *a, const struct u8_syntax_span_slice_triple *b) {
    return a->first == b->first && syntax_span_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int u8_syntax_span_slice_triple_compare(const struct u8_syntax_span_slice_triple *a, const struct u8_syntax_span_slice_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_ast_attr_list_pair_list slice_ast_attr_list_pair_list_clone(struct slice_ast_attr_list_pair_list x) {
    struct slice_ast_attr_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_ast_attr_list_pair_clone(item);
    return copy;
}
bool slice_ast_attr_list_pair_list_equal(struct slice_ast_attr_list_pair_list a, struct slice_ast_attr_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_ast_attr_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_ast_attr_list_pair_list_compare(struct slice_ast_attr_list_pair_list a, struct slice_ast_attr_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_ast_attr_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_syntax_span_pair bool_syntax_span_pair_clone(struct bool_syntax_span_pair x) {
    return x;
}
bool bool_syntax_span_pair_equal(struct bool_syntax_span_pair a, struct bool_syntax_span_pair b) {
    return a.first == b.first && syntax_span_equal(a.second, b.second);
}
int bool_syntax_span_pair_compare(struct bool_syntax_span_pair a, struct bool_syntax_span_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : syntax_span_compare(a.second, b.second);
}
struct bool_syntax_span_pair_option bool_syntax_span_pair_option_clone(struct bool_syntax_span_pair_option x) {
    return x;
}
bool bool_syntax_span_pair_option_equal(struct bool_syntax_span_pair_option a, struct bool_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || bool_syntax_span_pair_equal(a.value, b.value));
}
int bool_syntax_span_pair_option_compare(struct bool_syntax_span_pair_option a, struct bool_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_syntax_span_pair_compare(a.value, b.value);
}
struct slice_syntax_span_option_pair slice_syntax_span_option_pair_clone(const struct slice_syntax_span_option_pair *x) {
    return *x;
}
bool slice_syntax_span_option_pair_equal(const struct slice_syntax_span_option_pair *a, const struct slice_syntax_span_option_pair *b) {
    return slice_equal(a->first, b->first) && syntax_span_option_equal(a->second, b->second);
}
int slice_syntax_span_option_pair_compare(const struct slice_syntax_span_option_pair *a, const struct slice_syntax_span_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : syntax_span_option_compare(a->second, b->second);
}
struct slice_syntax_span_option_pair_x2 slice_syntax_span_option_pair_x2_clone(const struct slice_syntax_span_option_pair_x2 *x) {
    return *x;
}
bool slice_syntax_span_option_pair_x2_equal(const struct slice_syntax_span_option_pair_x2 *a, const struct slice_syntax_span_option_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_syntax_span_option_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_syntax_span_option_pair_x2_compare(const struct slice_syntax_span_option_pair_x2 *a, const struct slice_syntax_span_option_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_syntax_span_option_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_ast_action_ref_map slice_ast_action_ref_map_clone(struct slice_ast_action_ref_map x) {
    struct slice_ast_action_ref_map copy = COPY(x);
    return copy;
}
bool slice_ast_action_ref_map_equal(struct slice_ast_action_ref_map a, struct slice_ast_action_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && ast_action_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_ast_action_ref_map_compare(struct slice_ast_action_ref_map a, struct slice_ast_action_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : ast_action_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct instance_list_option instance_list_option_clone(struct instance_list_option x) {
    struct instance_list_option copy = x;
    if (copy.some) copy.value = instance_list_clone(copy.value);
    return copy;
}
bool instance_list_option_equal(struct instance_list_option a, struct instance_list_option b) {
    return a.some == b.some && (!a.some || instance_list_equal(a.value, b.value));
}
int instance_list_option_compare(struct instance_list_option a, struct instance_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return instance_list_compare(a.value, b.value);
}
struct slice_syntax_span_set_pair slice_syntax_span_set_pair_clone(const struct slice_syntax_span_set_pair *x) {
    struct slice_syntax_span_set_pair copy = *x;
    copy.second = syntax_span_set_clone(copy.second);
    return copy;
}
bool slice_syntax_span_set_pair_equal(const struct slice_syntax_span_set_pair *a, const struct slice_syntax_span_set_pair *b) {
    return slice_equal(a->first, b->first) && syntax_span_set_equal(a->second, b->second);
}
int slice_syntax_span_set_pair_compare(const struct slice_syntax_span_set_pair *a, const struct slice_syntax_span_set_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : syntax_span_set_compare(a->second, b->second);
}
struct slice_syntax_span_set_pair_option slice_syntax_span_set_pair_option_clone(struct slice_syntax_span_set_pair_option x) {
    struct slice_syntax_span_set_pair_option copy = x;
    if (copy.some) copy.value = slice_syntax_span_set_pair_clone(&copy.value);
    return copy;
}
bool slice_syntax_span_set_pair_option_equal(struct slice_syntax_span_set_pair_option a, struct slice_syntax_span_set_pair_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_set_pair_equal(&a.value, &b.value));
}
int slice_syntax_span_set_pair_option_compare(struct slice_syntax_span_set_pair_option a, struct slice_syntax_span_set_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_set_pair_compare(&a.value, &b.value);
}
struct slice_slice_expr_ref_triple slice_slice_expr_ref_triple_clone(const struct slice_slice_expr_ref_triple *x) {
    return *x;
}
bool slice_slice_expr_ref_triple_equal(const struct slice_slice_expr_ref_triple *a, const struct slice_slice_expr_ref_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && (a->third == b->third || (a->third && b->third && expr_equal(a->third, b->third)));
}
int slice_slice_expr_ref_triple_compare(const struct slice_slice_expr_ref_triple *a, const struct slice_slice_expr_ref_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : (!a->third || !b->third ? !!a->third - !!b->third : expr_compare(a->third, b->third));
}
struct slice_slice_expr_ref_triple_option slice_slice_expr_ref_triple_option_clone(struct slice_slice_expr_ref_triple_option x) {
    return x;
}
bool slice_slice_expr_ref_triple_option_equal(struct slice_slice_expr_ref_triple_option a, struct slice_slice_expr_ref_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_expr_ref_triple_equal(&a.value, &b.value));
}
int slice_slice_expr_ref_triple_option_compare(struct slice_slice_expr_ref_triple_option a, struct slice_slice_expr_ref_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_expr_ref_triple_compare(&a.value, &b.value);
}
struct expr_ref_expr_ref_pair expr_ref_expr_ref_pair_clone(struct expr_ref_expr_ref_pair x) {
    return x;
}
bool expr_ref_expr_ref_pair_equal(struct expr_ref_expr_ref_pair a, struct expr_ref_expr_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && expr_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && expr_equal(a.second, b.second)));
}
int expr_ref_expr_ref_pair_compare(struct expr_ref_expr_ref_pair a, struct expr_ref_expr_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : expr_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expr_compare(a.second, b.second));
}
struct expr_ref_expr_ref_pair_option expr_ref_expr_ref_pair_option_clone(struct expr_ref_expr_ref_pair_option x) {
    return x;
}
bool expr_ref_expr_ref_pair_option_equal(struct expr_ref_expr_ref_pair_option a, struct expr_ref_expr_ref_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_expr_ref_pair_equal(a.value, b.value));
}
int expr_ref_expr_ref_pair_option_compare(struct expr_ref_expr_ref_pair_option a, struct expr_ref_expr_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_expr_ref_pair_compare(a.value, b.value);
}
struct slice_expr_list_pair_list slice_expr_list_pair_list_clone(struct slice_expr_list_pair_list x) {
    struct slice_expr_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_expr_list_pair_clone(item);
    return copy;
}
bool slice_expr_list_pair_list_equal(struct slice_expr_list_pair_list a, struct slice_expr_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_expr_list_pair_list_compare(struct slice_expr_list_pair_list a, struct slice_expr_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_ref_ast_attr_list_pair ast_attr_ref_ast_attr_list_pair_clone(const struct ast_attr_ref_ast_attr_list_pair *x) {
    struct ast_attr_ref_ast_attr_list_pair copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool ast_attr_ref_ast_attr_list_pair_equal(const struct ast_attr_ref_ast_attr_list_pair *a, const struct ast_attr_ref_ast_attr_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_attr_equal(a->first, b->first))) && ast_attr_list_equal(a->second, b->second);
}
int ast_attr_ref_ast_attr_list_pair_compare(const struct ast_attr_ref_ast_attr_list_pair *a, const struct ast_attr_ref_ast_attr_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_attr_compare(a->first, b->first));
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct syntax_span_bool_option_u32_triple syntax_span_bool_option_u32_triple_clone(const struct syntax_span_bool_option_u32_triple *x) {
    return *x;
}
bool syntax_span_bool_option_u32_triple_equal(const struct syntax_span_bool_option_u32_triple *a, const struct syntax_span_bool_option_u32_triple *b) {
    return syntax_span_equal(a->first, b->first) && bool_option_equal(a->second, b->second) && a->third == b->third;
}
int syntax_span_bool_option_u32_triple_compare(const struct syntax_span_bool_option_u32_triple *a, const struct syntax_span_bool_option_u32_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = bool_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_ast_file_pair slice_ast_file_pair_clone(const struct slice_ast_file_pair *x) {
    struct slice_ast_file_pair copy = *x;
    copy.second = ast_file_clone(&copy.second);
    return copy;
}
bool slice_ast_file_pair_equal(const struct slice_ast_file_pair *a, const struct slice_ast_file_pair *b) {
    return slice_equal(a->first, b->first) && ast_file_equal(&a->second, &b->second);
}
int slice_ast_file_pair_compare(const struct slice_ast_file_pair *a, const struct slice_ast_file_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : ast_file_compare(&a->second, &b->second);
}
struct ast_file_size_size_map_pair ast_file_size_size_map_pair_clone(const struct ast_file_size_size_map_pair *x) {
    struct ast_file_size_size_map_pair copy = *x;
    copy.first = ast_file_clone(&copy.first);
    copy.second = size_size_map_clone(copy.second);
    return copy;
}
bool ast_file_size_size_map_pair_equal(const struct ast_file_size_size_map_pair *a, const struct ast_file_size_size_map_pair *b) {
    return ast_file_equal(&a->first, &b->first) && size_size_map_equal(a->second, b->second);
}
int ast_file_size_size_map_pair_compare(const struct ast_file_size_size_map_pair *a, const struct ast_file_size_size_map_pair *b) {
    int order = ast_file_compare(&a->first, &b->first);
    return order ? order : size_size_map_compare(a->second, b->second);
}
struct syntax_span_ast_attr_list_pair syntax_span_ast_attr_list_pair_clone(const struct syntax_span_ast_attr_list_pair *x) {
    struct syntax_span_ast_attr_list_pair copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool syntax_span_ast_attr_list_pair_equal(const struct syntax_span_ast_attr_list_pair *a, const struct syntax_span_ast_attr_list_pair *b) {
    return syntax_span_equal(a->first, b->first) && ast_attr_list_equal(a->second, b->second);
}
int syntax_span_ast_attr_list_pair_compare(const struct syntax_span_ast_attr_list_pair *a, const struct syntax_span_ast_attr_list_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct syntax_span_ast_attr_list_pair_option syntax_span_ast_attr_list_pair_option_clone(struct syntax_span_ast_attr_list_pair_option x) {
    struct syntax_span_ast_attr_list_pair_option copy = x;
    if (copy.some) copy.value = syntax_span_ast_attr_list_pair_clone(&copy.value);
    return copy;
}
bool syntax_span_ast_attr_list_pair_option_equal(struct syntax_span_ast_attr_list_pair_option a, struct syntax_span_ast_attr_list_pair_option b) {
    return a.some == b.some && (!a.some || syntax_span_ast_attr_list_pair_equal(&a.value, &b.value));
}
int syntax_span_ast_attr_list_pair_option_compare(struct syntax_span_ast_attr_list_pair_option a, struct syntax_span_ast_attr_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_span_ast_attr_list_pair_compare(&a.value, &b.value);
}
struct syntax_scope_scope_list syntax_scope_scope_list_clone(struct syntax_scope_scope_list x) {
    struct syntax_scope_scope_list copy = COPY(x);
    EACH (item, copy) *item = syntax_scope_scope_clone(item);
    return copy;
}
bool syntax_scope_scope_list_equal(struct syntax_scope_scope_list a, struct syntax_scope_scope_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_scope_scope_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_scope_scope_list_compare(struct syntax_scope_scope_list a, struct syntax_scope_scope_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_scope_scope_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_expr_list_syntax_span_triple_list slice_expr_list_syntax_span_triple_list_clone(struct slice_expr_list_syntax_span_triple_list x) {
    struct slice_expr_list_syntax_span_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_expr_list_syntax_span_triple_clone(item);
    return copy;
}
bool slice_expr_list_syntax_span_triple_list_equal(struct slice_expr_list_syntax_span_triple_list a, struct slice_expr_list_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_list_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_expr_list_syntax_span_triple_list_compare(struct slice_expr_list_syntax_span_triple_list a, struct slice_expr_list_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_list_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_syntax_span_slice_triple_list slice_list_syntax_span_slice_triple_list_clone(struct slice_list_syntax_span_slice_triple_list x) {
    struct slice_list_syntax_span_slice_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_list_syntax_span_slice_triple_clone(item);
    return copy;
}
bool slice_list_syntax_span_slice_triple_list_equal(struct slice_list_syntax_span_slice_triple_list a, struct slice_list_syntax_span_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_list_syntax_span_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_list_syntax_span_slice_triple_list_compare(struct slice_list_syntax_span_slice_triple_list a, struct slice_list_syntax_span_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_list_syntax_span_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_list_syntax_span_slice_triple slice_list_syntax_span_slice_triple_clone(const struct slice_list_syntax_span_slice_triple *x) {
    struct slice_list_syntax_span_slice_triple copy = *x;
    copy.first = slice_list_clone(copy.first);
    return copy;
}
bool slice_list_syntax_span_slice_triple_equal(const struct slice_list_syntax_span_slice_triple *a, const struct slice_list_syntax_span_slice_triple *b) {
    return slice_list_equal(a->first, b->first) && syntax_span_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slice_list_syntax_span_slice_triple_compare(const struct slice_list_syntax_span_slice_triple *a, const struct slice_list_syntax_span_slice_triple *b) {
    int order = slice_list_compare(a->first, b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct u32_hidden_pair_list u32_hidden_pair_list_clone(struct u32_hidden_pair_list x) {
    struct u32_hidden_pair_list copy = COPY(x);
    return copy;
}
bool u32_hidden_pair_list_equal(struct u32_hidden_pair_list a, struct u32_hidden_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_hidden_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_hidden_pair_list_compare(struct u32_hidden_pair_list a, struct u32_hidden_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_hidden_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_hidden_pair u32_hidden_pair_clone(const struct u32_hidden_pair *x) {
    return *x;
}
bool u32_hidden_pair_equal(const struct u32_hidden_pair *a, const struct u32_hidden_pair *b) {
    return a->first == b->first && hidden_equal(&a->second, &b->second);
}
int u32_hidden_pair_compare(const struct u32_hidden_pair *a, const struct u32_hidden_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : hidden_compare(&a->second, &b->second);
}
struct ast_file_ref_ast_file_ref_pair ast_file_ref_ast_file_ref_pair_clone(struct ast_file_ref_ast_file_ref_pair x) {
    return x;
}
bool ast_file_ref_ast_file_ref_pair_equal(struct ast_file_ref_ast_file_ref_pair a, struct ast_file_ref_ast_file_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_file_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && ast_file_equal(a.second, b.second)));
}
int ast_file_ref_ast_file_ref_pair_compare(struct ast_file_ref_ast_file_ref_pair a, struct ast_file_ref_ast_file_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_file_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : ast_file_compare(a.second, b.second));
}
struct slice_slice_syntax_span_pair_option_map slice_slice_syntax_span_pair_option_map_clone(struct slice_slice_syntax_span_pair_option_map x) {
    struct slice_slice_syntax_span_pair_option_map copy = COPY(x);
    return copy;
}
bool slice_slice_syntax_span_pair_option_map_equal(struct slice_slice_syntax_span_pair_option_map a, struct slice_slice_syntax_span_pair_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_syntax_span_pair_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_syntax_span_pair_option_map_compare(struct slice_slice_syntax_span_pair_option_map a, struct slice_slice_syntax_span_pair_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_syntax_span_pair_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_syntax_span_pair_option_pair slice_slice_syntax_span_pair_option_pair_clone(const struct slice_slice_syntax_span_pair_option_pair *x) {
    return *x;
}
bool slice_slice_syntax_span_pair_option_pair_equal(const struct slice_slice_syntax_span_pair_option_pair *a, const struct slice_slice_syntax_span_pair_option_pair *b) {
    return slice_equal(a->first, b->first) && slice_syntax_span_pair_option_equal(a->second, b->second);
}
int slice_slice_syntax_span_pair_option_pair_compare(const struct slice_slice_syntax_span_pair_option_pair *a, const struct slice_slice_syntax_span_pair_option_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_syntax_span_pair_option_compare(a->second, b->second);
}
struct expr_ref_ast_attr_list_pair_list expr_ref_ast_attr_list_pair_list_clone(struct expr_ref_ast_attr_list_pair_list x) {
    struct expr_ref_ast_attr_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = expr_ref_ast_attr_list_pair_clone(item);
    return copy;
}
bool expr_ref_ast_attr_list_pair_list_equal(struct expr_ref_ast_attr_list_pair_list a, struct expr_ref_ast_attr_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_ast_attr_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_ast_attr_list_pair_list_compare(struct expr_ref_ast_attr_list_pair_list a, struct expr_ref_ast_attr_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_ast_attr_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_ast_attr_list_pair expr_ref_ast_attr_list_pair_clone(const struct expr_ref_ast_attr_list_pair *x) {
    struct expr_ref_ast_attr_list_pair copy = *x;
    copy.second = ast_attr_list_clone(copy.second);
    return copy;
}
bool expr_ref_ast_attr_list_pair_equal(const struct expr_ref_ast_attr_list_pair *a, const struct expr_ref_ast_attr_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && ast_attr_list_equal(a->second, b->second);
}
int expr_ref_ast_attr_list_pair_compare(const struct expr_ref_ast_attr_list_pair *a, const struct expr_ref_ast_attr_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : ast_attr_list_compare(a->second, b->second);
}
struct size_ast_attr_pair_list size_ast_attr_pair_list_clone(struct size_ast_attr_pair_list x) {
    struct size_ast_attr_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_ast_attr_pair_clone(item);
    return copy;
}
bool size_ast_attr_pair_list_equal(struct size_ast_attr_pair_list a, struct size_ast_attr_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_ast_attr_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_ast_attr_pair_list_compare(struct size_ast_attr_pair_list a, struct size_ast_attr_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_ast_attr_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_module_decl_map slice_module_decl_map_clone(struct slice_module_decl_map x) {
    struct slice_module_decl_map copy = COPY(x);
    EACH (item, copy) {
        item->value = module_decl_clone(&item->value);
    }
    return copy;
}
bool slice_module_decl_map_equal(struct slice_module_decl_map a, struct slice_module_decl_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && module_decl_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_module_decl_map_compare(struct slice_module_decl_map a, struct slice_module_decl_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = module_decl_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_ast_shape_decl_map slice_ast_shape_decl_map_clone(struct slice_ast_shape_decl_map x) {
    struct slice_ast_shape_decl_map copy = COPY(x);
    EACH (item, copy) {
        item->value = ast_shape_decl_clone(&item->value);
    }
    return copy;
}
bool slice_ast_shape_decl_map_equal(struct slice_ast_shape_decl_map a, struct slice_ast_shape_decl_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && ast_shape_decl_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_ast_shape_decl_map_compare(struct slice_ast_shape_decl_map a, struct slice_ast_shape_decl_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = ast_shape_decl_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_syntax_span_bool_triple_list expr_ref_syntax_span_bool_triple_list_clone(struct expr_ref_syntax_span_bool_triple_list x) {
    struct expr_ref_syntax_span_bool_triple_list copy = COPY(x);
    return copy;
}
bool expr_ref_syntax_span_bool_triple_list_equal(struct expr_ref_syntax_span_bool_triple_list a, struct expr_ref_syntax_span_bool_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(expr_ref_syntax_span_bool_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int expr_ref_syntax_span_bool_triple_list_compare(struct expr_ref_syntax_span_bool_triple_list a, struct expr_ref_syntax_span_bool_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = expr_ref_syntax_span_bool_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_ref_syntax_span_bool_triple expr_ref_syntax_span_bool_triple_clone(const struct expr_ref_syntax_span_bool_triple *x) {
    return *x;
}
bool expr_ref_syntax_span_bool_triple_equal(const struct expr_ref_syntax_span_bool_triple *a, const struct expr_ref_syntax_span_bool_triple *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && syntax_span_equal(a->second, b->second) && a->third == b->third;
}
int expr_ref_syntax_span_bool_triple_compare(const struct expr_ref_syntax_span_bool_triple *a, const struct expr_ref_syntax_span_bool_triple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    if (!order) order = syntax_span_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct slice_expr_expr_triple_list slice_expr_expr_triple_list_clone(struct slice_expr_expr_triple_list x) {
    struct slice_expr_expr_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_expr_expr_triple_clone(item);
    return copy;
}
bool slice_expr_expr_triple_list_equal(struct slice_expr_expr_triple_list a, struct slice_expr_expr_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_expr_expr_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_expr_expr_triple_list_compare(struct slice_expr_expr_triple_list a, struct slice_expr_expr_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_expr_expr_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_kind_slice_pair_list_list scope_kind_slice_pair_list_list_clone(struct scope_kind_slice_pair_list_list x) {
    struct scope_kind_slice_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = scope_kind_slice_pair_list_clone((*item));
    return copy;
}
bool scope_kind_slice_pair_list_list_equal(struct scope_kind_slice_pair_list_list a, struct scope_kind_slice_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_kind_slice_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scope_kind_slice_pair_list_list_compare(struct scope_kind_slice_pair_list_list a, struct scope_kind_slice_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_kind_slice_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_kind_slice_pair_list scope_kind_slice_pair_list_clone(struct scope_kind_slice_pair_list x) {
    struct scope_kind_slice_pair_list copy = COPY(x);
    return copy;
}
bool scope_kind_slice_pair_list_equal(struct scope_kind_slice_pair_list a, struct scope_kind_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_kind_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scope_kind_slice_pair_list_compare(struct scope_kind_slice_pair_list a, struct scope_kind_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_kind_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_kind_slice_pair_slice_map_list scope_kind_slice_pair_slice_map_list_clone(struct scope_kind_slice_pair_slice_map_list x) {
    struct scope_kind_slice_pair_slice_map_list copy = COPY(x);
    EACH (item, copy) *item = scope_kind_slice_pair_slice_map_clone((*item));
    return copy;
}
bool scope_kind_slice_pair_slice_map_list_equal(struct scope_kind_slice_pair_slice_map_list a, struct scope_kind_slice_pair_slice_map_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_kind_slice_pair_slice_map_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int scope_kind_slice_pair_slice_map_list_compare(struct scope_kind_slice_pair_slice_map_list a, struct scope_kind_slice_pair_slice_map_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_kind_slice_pair_slice_map_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_clone(const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *x) {
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair copy = *x;
    copy.first = scope_kind_slice_pair_slice_map_list_clone(copy.first);
    copy.second = syntax_scope_scope_list_clone(copy.second);
    return copy;
}
bool scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_equal(const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *a, const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *b) {
    return scope_kind_slice_pair_slice_map_list_equal(a->first, b->first) && syntax_scope_scope_list_equal(a->second, b->second);
}
int scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_compare(const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *a, const struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair *b) {
    int order = scope_kind_slice_pair_slice_map_list_compare(a->first, b->first);
    return order ? order : syntax_scope_scope_list_compare(a->second, b->second);
}
struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_clone(struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option x) {
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option copy = x;
    if (copy.some) copy.value = scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_clone(&copy.value);
    return copy;
}
bool scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_equal(struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option a, struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option b) {
    return a.some == b.some && (!a.some || scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_equal(&a.value, &b.value));
}
int scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option_compare(struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option a, struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_compare(&a.value, &b.value);
}
struct slice_ast_file_shared_map slice_ast_file_shared_map_clone(struct slice_ast_file_shared_map x) {
    struct slice_ast_file_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool slice_ast_file_shared_map_equal(struct slice_ast_file_shared_map a, struct slice_ast_file_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && ast_file_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_ast_file_shared_map_compare(struct slice_ast_file_shared_map a, struct slice_ast_file_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : ast_file_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_expr_ref_pair size_expr_ref_pair_clone(struct size_expr_ref_pair x) {
    return x;
}
bool size_expr_ref_pair_equal(struct size_expr_ref_pair a, struct size_expr_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && expr_equal(a.second, b.second)));
}
int size_expr_ref_pair_compare(struct size_expr_ref_pair a, struct size_expr_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expr_compare(a.second, b.second));
}
struct size_expr_ref_pair_option size_expr_ref_pair_option_clone(struct size_expr_ref_pair_option x) {
    return x;
}
bool size_expr_ref_pair_option_equal(struct size_expr_ref_pair_option a, struct size_expr_ref_pair_option b) {
    return a.some == b.some && (!a.some || size_expr_ref_pair_equal(a.value, b.value));
}
int size_expr_ref_pair_option_compare(struct size_expr_ref_pair_option a, struct size_expr_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_expr_ref_pair_compare(a.value, b.value);
}
struct slice_slice_option_syntax_span_triple_list slice_slice_option_syntax_span_triple_list_clone(struct slice_slice_option_syntax_span_triple_list x) {
    struct slice_slice_option_syntax_span_triple_list copy = COPY(x);
    return copy;
}
bool slice_slice_option_syntax_span_triple_list_equal(struct slice_slice_option_syntax_span_triple_list a, struct slice_slice_option_syntax_span_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_option_syntax_span_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_option_syntax_span_triple_list_compare(struct slice_slice_option_syntax_span_triple_list a, struct slice_slice_option_syntax_span_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_option_syntax_span_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_option_syntax_span_triple slice_slice_option_syntax_span_triple_clone(const struct slice_slice_option_syntax_span_triple *x) {
    return *x;
}
bool slice_slice_option_syntax_span_triple_equal(const struct slice_slice_option_syntax_span_triple *a, const struct slice_slice_option_syntax_span_triple *b) {
    return slice_equal(a->first, b->first) && slice_option_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int slice_slice_option_syntax_span_triple_compare(const struct slice_slice_option_syntax_span_triple *a, const struct slice_slice_option_syntax_span_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_option_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct slice_scope_kind_slice_pair_list_map slice_scope_kind_slice_pair_list_map_clone(struct slice_scope_kind_slice_pair_list_map x) {
    struct slice_scope_kind_slice_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = scope_kind_slice_pair_list_clone(item->value);
    }
    return copy;
}
bool slice_scope_kind_slice_pair_list_map_equal(struct slice_scope_kind_slice_pair_list_map a, struct slice_scope_kind_slice_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && scope_kind_slice_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_scope_kind_slice_pair_list_map_compare(struct slice_scope_kind_slice_pair_list_map a, struct slice_scope_kind_slice_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = scope_kind_slice_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_mut_syntax_span_pair_list slice_mut_syntax_span_pair_list_clone(struct slice_mut_syntax_span_pair_list x) {
    struct slice_mut_syntax_span_pair_list copy = COPY(x);
    return copy;
}
bool slice_mut_syntax_span_pair_list_equal(struct slice_mut_syntax_span_pair_list a, struct slice_mut_syntax_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_mut_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_mut_syntax_span_pair_list_compare(struct slice_mut_syntax_span_pair_list a, struct slice_mut_syntax_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_mut_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_mut_syntax_span_pair slice_mut_syntax_span_pair_clone(const struct slice_mut_syntax_span_pair *x) {
    return *x;
}
bool slice_mut_syntax_span_pair_equal(const struct slice_mut_syntax_span_pair *a, const struct slice_mut_syntax_span_pair *b) {
    return (a->first == b->first || (a->first && b->first && slice_equal((*a->first), (*b->first)))) && syntax_span_equal(a->second, b->second);
}
int slice_mut_syntax_span_pair_compare(const struct slice_mut_syntax_span_pair *a, const struct slice_mut_syntax_span_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : slice_compare((*a->first), (*b->first)));
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct syntax_span_slice_option_map syntax_span_slice_option_map_clone(struct syntax_span_slice_option_map x) {
    struct syntax_span_slice_option_map copy = COPY(x);
    return copy;
}
bool syntax_span_slice_option_map_equal(struct syntax_span_slice_option_map a, struct syntax_span_slice_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && slice_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_slice_option_map_compare(struct syntax_span_slice_option_map a, struct syntax_span_slice_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_file_ref_summary_shared_pair ast_file_file_ref_summary_shared_pair_clone(const struct ast_file_file_ref_summary_shared_pair *x) {
    struct ast_file_file_ref_summary_shared_pair copy = *x;
    copy.first = ast_file_clone(&copy.first);
    copy.second = SHARE(copy.second);
    return copy;
}
bool ast_file_file_ref_summary_shared_pair_equal(const struct ast_file_file_ref_summary_shared_pair *a, const struct ast_file_file_ref_summary_shared_pair *b) {
    return ast_file_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && file_ref_summary_equal(a->second, b->second)));
}
int ast_file_file_ref_summary_shared_pair_compare(const struct ast_file_file_ref_summary_shared_pair *a, const struct ast_file_file_ref_summary_shared_pair *b) {
    int order = ast_file_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : file_ref_summary_compare(a->second, b->second));
}
struct slice_syntax_span_syntax_span_pair_pair slice_syntax_span_syntax_span_pair_pair_clone(const struct slice_syntax_span_syntax_span_pair_pair *x) {
    return *x;
}
bool slice_syntax_span_syntax_span_pair_pair_equal(const struct slice_syntax_span_syntax_span_pair_pair *a, const struct slice_syntax_span_syntax_span_pair_pair *b) {
    return slice_equal(a->first, b->first) && syntax_span_syntax_span_pair_equal(&a->second, &b->second);
}
int slice_syntax_span_syntax_span_pair_pair_compare(const struct slice_syntax_span_syntax_span_pair_pair *a, const struct slice_syntax_span_syntax_span_pair_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : syntax_span_syntax_span_pair_compare(&a->second, &b->second);
}
struct slice_syntax_span_syntax_span_pair_pair_option slice_syntax_span_syntax_span_pair_pair_option_clone(struct slice_syntax_span_syntax_span_pair_pair_option x) {
    return x;
}
bool slice_syntax_span_syntax_span_pair_pair_option_equal(struct slice_syntax_span_syntax_span_pair_pair_option a, struct slice_syntax_span_syntax_span_pair_pair_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_syntax_span_pair_pair_equal(&a.value, &b.value));
}
int slice_syntax_span_syntax_span_pair_pair_option_compare(struct slice_syntax_span_syntax_span_pair_pair_option a, struct slice_syntax_span_syntax_span_pair_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_syntax_span_pair_pair_compare(&a.value, &b.value);
}
struct slice_syntax_span_map_option slice_syntax_span_map_option_clone(struct slice_syntax_span_map_option x) {
    struct slice_syntax_span_map_option copy = x;
    if (copy.some) copy.value = slice_syntax_span_map_clone(copy.value);
    return copy;
}
bool slice_syntax_span_map_option_equal(struct slice_syntax_span_map_option a, struct slice_syntax_span_map_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_map_equal(a.value, b.value));
}
int slice_syntax_span_map_option_compare(struct slice_syntax_span_map_option a, struct slice_syntax_span_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_map_compare(a.value, b.value);
}
struct size_size_slice_syntax_span_tuple size_size_slice_syntax_span_tuple_clone(const struct size_size_slice_syntax_span_tuple *x) {
    return *x;
}
bool size_size_slice_syntax_span_tuple_equal(const struct size_size_slice_syntax_span_tuple *a, const struct size_size_slice_syntax_span_tuple *b) {
    return a->first == b->first && a->second == b->second && slice_equal(a->third, b->third) && syntax_span_equal(a->fourth, b->fourth);
}
int size_size_slice_syntax_span_tuple_compare(const struct size_size_slice_syntax_span_tuple *a, const struct size_size_slice_syntax_span_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = slice_compare(a->third, b->third);
    return order ? order : syntax_span_compare(a->fourth, b->fourth);
}
struct file_ref_summary_list file_ref_summary_list_clone(struct file_ref_summary_list x) {
    struct file_ref_summary_list copy = COPY(x);
    EACH (item, copy) *item = file_ref_summary_clone(item);
    return copy;
}
bool file_ref_summary_list_equal(struct file_ref_summary_list a, struct file_ref_summary_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(file_ref_summary_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int file_ref_summary_list_compare(struct file_ref_summary_list a, struct file_ref_summary_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = file_ref_summary_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_file_syntax_scope_scope_list_pair ast_file_syntax_scope_scope_list_pair_clone(const struct ast_file_syntax_scope_scope_list_pair *x) {
    struct ast_file_syntax_scope_scope_list_pair copy = *x;
    copy.first = ast_file_clone(&copy.first);
    copy.second = syntax_scope_scope_list_clone(copy.second);
    return copy;
}
bool ast_file_syntax_scope_scope_list_pair_equal(const struct ast_file_syntax_scope_scope_list_pair *a, const struct ast_file_syntax_scope_scope_list_pair *b) {
    return ast_file_equal(&a->first, &b->first) && syntax_scope_scope_list_equal(a->second, b->second);
}
int ast_file_syntax_scope_scope_list_pair_compare(const struct ast_file_syntax_scope_scope_list_pair *a, const struct ast_file_syntax_scope_scope_list_pair *b) {
    int order = ast_file_compare(&a->first, &b->first);
    return order ? order : syntax_scope_scope_list_compare(a->second, b->second);
}
struct slice_syntax_span_pair_set slice_syntax_span_pair_set_clone(struct slice_syntax_span_pair_set x) {
    struct slice_syntax_span_pair_set copy = COPY(x);
    return copy;
}
bool slice_syntax_span_pair_set_equal(struct slice_syntax_span_pair_set a, struct slice_syntax_span_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_syntax_span_pair_set_compare(struct slice_syntax_span_pair_set a, struct slice_syntax_span_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_loaded_data_file_map slice_loaded_data_file_map_clone(struct slice_loaded_data_file_map x) {
    struct slice_loaded_data_file_map copy = COPY(x);
    return copy;
}
bool slice_loaded_data_file_map_equal(struct slice_loaded_data_file_map a, struct slice_loaded_data_file_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && loaded_data_file_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_loaded_data_file_map_compare(struct slice_loaded_data_file_map a, struct slice_loaded_data_file_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = loaded_data_file_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_map_bool_pair slice_syntax_span_map_bool_pair_clone(const struct slice_syntax_span_map_bool_pair *x) {
    struct slice_syntax_span_map_bool_pair copy = *x;
    copy.first = slice_syntax_span_map_clone(copy.first);
    return copy;
}
bool slice_syntax_span_map_bool_pair_equal(const struct slice_syntax_span_map_bool_pair *a, const struct slice_syntax_span_map_bool_pair *b) {
    return slice_syntax_span_map_equal(a->first, b->first) && a->second == b->second;
}
int slice_syntax_span_map_bool_pair_compare(const struct slice_syntax_span_map_bool_pair *a, const struct slice_syntax_span_map_bool_pair *b) {
    int order = slice_syntax_span_map_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct syntax_scope_scope_option_list syntax_scope_scope_option_list_clone(struct syntax_scope_scope_option_list x) {
    struct syntax_scope_scope_option_list copy = COPY(x);
    EACH (item, copy) *item = syntax_scope_scope_option_clone((*item));
    return copy;
}
bool syntax_scope_scope_option_list_equal(struct syntax_scope_scope_option_list a, struct syntax_scope_scope_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_scope_scope_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int syntax_scope_scope_option_list_compare(struct syntax_scope_scope_option_list a, struct syntax_scope_scope_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_scope_scope_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_scope_scope_option syntax_scope_scope_option_clone(struct syntax_scope_scope_option x) {
    struct syntax_scope_scope_option copy = x;
    if (copy.some) copy.value = syntax_scope_scope_clone(&copy.value);
    return copy;
}
bool syntax_scope_scope_option_equal(struct syntax_scope_scope_option a, struct syntax_scope_scope_option b) {
    return a.some == b.some && (!a.some || syntax_scope_scope_equal(&a.value, &b.value));
}
int syntax_scope_scope_option_compare(struct syntax_scope_scope_option a, struct syntax_scope_scope_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return syntax_scope_scope_compare(&a.value, &b.value);
}
struct slice_scope_kind_slice_pair_list_map_option_list slice_scope_kind_slice_pair_list_map_option_list_clone(struct slice_scope_kind_slice_pair_list_map_option_list x) {
    struct slice_scope_kind_slice_pair_list_map_option_list copy = COPY(x);
    EACH (item, copy) *item = slice_scope_kind_slice_pair_list_map_option_clone((*item));
    return copy;
}
bool slice_scope_kind_slice_pair_list_map_option_list_equal(struct slice_scope_kind_slice_pair_list_map_option_list a, struct slice_scope_kind_slice_pair_list_map_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_scope_kind_slice_pair_list_map_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_scope_kind_slice_pair_list_map_option_list_compare(struct slice_scope_kind_slice_pair_list_map_option_list a, struct slice_scope_kind_slice_pair_list_map_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_scope_kind_slice_pair_list_map_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_scope_kind_slice_pair_list_map_option slice_scope_kind_slice_pair_list_map_option_clone(struct slice_scope_kind_slice_pair_list_map_option x) {
    struct slice_scope_kind_slice_pair_list_map_option copy = x;
    if (copy.some) copy.value = slice_scope_kind_slice_pair_list_map_clone(copy.value);
    return copy;
}
bool slice_scope_kind_slice_pair_list_map_option_equal(struct slice_scope_kind_slice_pair_list_map_option a, struct slice_scope_kind_slice_pair_list_map_option b) {
    return a.some == b.some && (!a.some || slice_scope_kind_slice_pair_list_map_equal(a.value, b.value));
}
int slice_scope_kind_slice_pair_list_map_option_compare(struct slice_scope_kind_slice_pair_list_map_option a, struct slice_scope_kind_slice_pair_list_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_scope_kind_slice_pair_list_map_compare(a.value, b.value);
}
struct ast_file_file_ref_summary_shared_pair_partial_result ast_file_file_ref_summary_shared_pair_partial_result_clone(const struct ast_file_file_ref_summary_shared_pair_partial_result *x) {
    struct ast_file_file_ref_summary_shared_pair_partial_result copy = *x;
    if (copy.ok) copy.value = ast_file_file_ref_summary_shared_pair_clone(&copy.value);
    if (!copy.ok) copy.error = partial_clone(&copy.error);
    return copy;
}
bool ast_file_file_ref_summary_shared_pair_partial_result_equal(const struct ast_file_file_ref_summary_shared_pair_partial_result *a, const struct ast_file_file_ref_summary_shared_pair_partial_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? ast_file_file_ref_summary_shared_pair_equal(&a->value, &b->value) : partial_equal(&a->error, &b->error);
}
int ast_file_file_ref_summary_shared_pair_partial_result_compare(const struct ast_file_file_ref_summary_shared_pair_partial_result *a, const struct ast_file_file_ref_summary_shared_pair_partial_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? ast_file_file_ref_summary_shared_pair_compare(&a->value, &b->value) : partial_compare(&a->error, &b->error);
}
struct ast_file_file_ref_summary_shared_pair_partial_result_option ast_file_file_ref_summary_shared_pair_partial_result_option_clone(struct ast_file_file_ref_summary_shared_pair_partial_result_option x) {
    struct ast_file_file_ref_summary_shared_pair_partial_result_option copy = x;
    if (copy.some) copy.value = ast_file_file_ref_summary_shared_pair_partial_result_clone(&copy.value);
    return copy;
}
bool ast_file_file_ref_summary_shared_pair_partial_result_option_equal(struct ast_file_file_ref_summary_shared_pair_partial_result_option a, struct ast_file_file_ref_summary_shared_pair_partial_result_option b) {
    return a.some == b.some && (!a.some || ast_file_file_ref_summary_shared_pair_partial_result_equal(&a.value, &b.value));
}
int ast_file_file_ref_summary_shared_pair_partial_result_option_compare(struct ast_file_file_ref_summary_shared_pair_partial_result_option a, struct ast_file_file_ref_summary_shared_pair_partial_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_file_file_ref_summary_shared_pair_partial_result_compare(&a.value, &b.value);
}
struct ast_component_list_ast_component_option_pair_list ast_component_list_ast_component_option_pair_list_clone(struct ast_component_list_ast_component_option_pair_list x) {
    struct ast_component_list_ast_component_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_component_list_ast_component_option_pair_clone(item);
    return copy;
}
bool ast_component_list_ast_component_option_pair_list_equal(struct ast_component_list_ast_component_option_pair_list a, struct ast_component_list_ast_component_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_component_list_ast_component_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_component_list_ast_component_option_pair_list_compare(struct ast_component_list_ast_component_option_pair_list a, struct ast_component_list_ast_component_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_component_list_ast_component_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_component_list_ast_component_option_pair_list_option ast_component_list_ast_component_option_pair_list_option_clone(struct ast_component_list_ast_component_option_pair_list_option x) {
    struct ast_component_list_ast_component_option_pair_list_option copy = x;
    if (copy.some) copy.value = ast_component_list_ast_component_option_pair_list_clone(copy.value);
    return copy;
}
bool ast_component_list_ast_component_option_pair_list_option_equal(struct ast_component_list_ast_component_option_pair_list_option a, struct ast_component_list_ast_component_option_pair_list_option b) {
    return a.some == b.some && (!a.some || ast_component_list_ast_component_option_pair_list_equal(a.value, b.value));
}
int ast_component_list_ast_component_option_pair_list_option_compare(struct ast_component_list_ast_component_option_pair_list_option a, struct ast_component_list_ast_component_option_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_component_list_ast_component_option_pair_list_compare(a.value, b.value);
}
struct ast_component_list_ast_component_option_pair ast_component_list_ast_component_option_pair_clone(const struct ast_component_list_ast_component_option_pair *x) {
    struct ast_component_list_ast_component_option_pair copy = *x;
    copy.first = ast_component_list_clone(copy.first);
    copy.second = ast_component_option_clone(copy.second);
    return copy;
}
bool ast_component_list_ast_component_option_pair_equal(const struct ast_component_list_ast_component_option_pair *a, const struct ast_component_list_ast_component_option_pair *b) {
    return ast_component_list_equal(a->first, b->first) && ast_component_option_equal(a->second, b->second);
}
int ast_component_list_ast_component_option_pair_compare(const struct ast_component_list_ast_component_option_pair *a, const struct ast_component_list_ast_component_option_pair *b) {
    int order = ast_component_list_compare(a->first, b->first);
    return order ? order : ast_component_option_compare(a->second, b->second);
}
struct scope_missing_elsewhere_pair_list scope_missing_elsewhere_pair_list_clone(struct scope_missing_elsewhere_pair_list x) {
    struct scope_missing_elsewhere_pair_list copy = COPY(x);
    EACH (item, copy) *item = scope_missing_elsewhere_pair_clone(item);
    return copy;
}
bool scope_missing_elsewhere_pair_list_equal(struct scope_missing_elsewhere_pair_list a, struct scope_missing_elsewhere_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_missing_elsewhere_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scope_missing_elsewhere_pair_list_compare(struct scope_missing_elsewhere_pair_list a, struct scope_missing_elsewhere_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_missing_elsewhere_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scope_missing_elsewhere_pair scope_missing_elsewhere_pair_clone(const struct scope_missing_elsewhere_pair *x) {
    struct scope_missing_elsewhere_pair copy = *x;
    copy.second = elsewhere_clone(&copy.second);
    return copy;
}
bool scope_missing_elsewhere_pair_equal(const struct scope_missing_elsewhere_pair *a, const struct scope_missing_elsewhere_pair *b) {
    return scope_missing_equal(&a->first, &b->first) && elsewhere_equal(&a->second, &b->second);
}
int scope_missing_elsewhere_pair_compare(const struct scope_missing_elsewhere_pair *a, const struct scope_missing_elsewhere_pair *b) {
    int order = scope_missing_compare(&a->first, &b->first);
    return order ? order : elsewhere_compare(&a->second, &b->second);
}
struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_clone(struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list x) {
    struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list copy = COPY(x);
    EACH (item, copy) *item = ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_clone(item);
    return copy;
}
bool ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_equal(struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list a, struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_compare(struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list a, struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_clone(const struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *x) {
    struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple copy = *x;
    copy.fourth = slice_u32_bool_triple_list_clone(copy.fourth);
    return copy;
}
bool ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_equal(const struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *a, const struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *b) {
    return (a->first == b->first || (a->first && b->first && ast_attr_list_equal((*a->first), (*b->first)))) && a->second == b->second && a->third == b->third && slice_u32_bool_triple_list_equal(a->fourth, b->fourth);
}
int ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_compare(const struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *a, const struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_attr_list_compare((*a->first), (*b->first)));
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : slice_u32_bool_triple_list_compare(a->fourth, b->fourth);
}
int syntax_span_order(const void *a, const void *b) {
    return syntax_span_compare((*(const struct syntax_span *)a), (*(const struct syntax_span *)b));
}
int shared_reads_reader_order(const void *a, const void *b) {
    return shared_reads_reader_compare((*(const struct shared_reads_reader *)a), (*(const struct shared_reads_reader *)b));
}
int u32_syntax_span_pair_order(const void *a, const void *b) {
    return u32_syntax_span_pair_compare((*(const struct u32_syntax_span_pair *)a), (*(const struct u32_syntax_span_pair *)b));
}
int syntax_span_slice_pair_order(const void *a, const void *b) {
    return syntax_span_slice_pair_compare(&(*(const struct syntax_span_slice_pair *)a), &(*(const struct syntax_span_slice_pair *)b));
}
int scope_kind_slice_pair_order(const void *a, const void *b) {
    return scope_kind_slice_pair_compare((*(const struct scope_kind_slice_pair *)a), (*(const struct scope_kind_slice_pair *)b));
}
int expr_ref_order(const void *a, const void *b) {
    return (!(*(const struct expr * const *)a) || !(*(const struct expr * const *)b) ? !!(*(const struct expr * const *)a) - !!(*(const struct expr * const *)b) : expr_compare(&(*(*(const struct expr * const *)a)), &(*(*(const struct expr * const *)b))));
}
int refinement_target_order(const void *a, const void *b) {
    return refinement_target_compare(&(*(const struct refinement_target *)a), &(*(const struct refinement_target *)b));
}
int syntax_span_syntax_span_pair_order(const void *a, const void *b) {
    return syntax_span_syntax_span_pair_compare(&(*(const struct syntax_span_syntax_span_pair *)a), &(*(const struct syntax_span_syntax_span_pair *)b));
}
int syntax_span_list_order(const void *a, const void *b) {
    return syntax_span_list_compare((*(const struct syntax_span_list *)a), (*(const struct syntax_span_list *)b));
}
int syntax_span_u32_slice_triple_order(const void *a, const void *b) {
    return syntax_span_u32_slice_triple_compare(&(*(const struct syntax_span_u32_slice_triple *)a), &(*(const struct syntax_span_u32_slice_triple *)b));
}
int syntax_span_u32_pair_order(const void *a, const void *b) {
    return syntax_span_u32_pair_compare((*(const struct syntax_span_u32_pair *)a), (*(const struct syntax_span_u32_pair *)b));
}
int slice_syntax_span_bool_triple_order(const void *a, const void *b) {
    return slice_syntax_span_bool_triple_compare(&(*(const struct slice_syntax_span_bool_triple *)a), &(*(const struct slice_syntax_span_bool_triple *)b));
}
int syntax_span_slice_slice_triple_order(const void *a, const void *b) {
    return syntax_span_slice_slice_triple_compare(&(*(const struct syntax_span_slice_slice_triple *)a), &(*(const struct syntax_span_slice_slice_triple *)b));
}
int slice_syntax_span_pair_order(const void *a, const void *b) {
    return slice_syntax_span_pair_compare(&(*(const struct slice_syntax_span_pair *)a), &(*(const struct slice_syntax_span_pair *)b));
}
