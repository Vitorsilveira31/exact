// Copies, equality and order of the types of svg-file.h.
#include "svg-file.h"

struct bounds bounds_clone(struct bounds x) {
    return x;
}
bool bounds_equal(struct bounds a, struct bounds b) {
    return a.bytes == b.bytes && a.rules == b.rules && a.declarations == b.declarations && a.nesting == b.nesting;
}
int bounds_compare(struct bounds a, struct bounds b) {
    int order = (a.bytes > b.bytes) - (a.bytes < b.bytes);
    if (!order) order = (a.rules > b.rules) - (a.rules < b.rules);
    if (!order) order = (a.declarations > b.declarations) - (a.declarations < b.declarations);
    return order ? order : (a.nesting > b.nesting) - (a.nesting < b.nesting);
}
struct class_lookup class_lookup_clone(const struct class_lookup *x) {
    struct class_lookup copy = *x;
    switch (copy.kind) {
    case CLASS_LOOKUP_SLICE:
        copy.slice = slice_list_clone(copy.slice);
        break;
    case CLASS_LOOKUP_SET:
        copy.set = slice_set_clone(copy.set);
        break;
    default:
        break;
    }
    return copy;
}
bool class_lookup_equal(const struct class_lookup *a, const struct class_lookup *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CLASS_LOOKUP_SLICE:
        return slice_list_equal(a->slice, b->slice);
    case CLASS_LOOKUP_SET:
        return slice_set_equal(a->set, b->set);
    default:
        return true;
    }
}
int class_lookup_compare(const struct class_lookup *a, const struct class_lookup *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CLASS_LOOKUP_SLICE: {
        return slice_list_compare(a->slice, b->slice);
    }
    case CLASS_LOOKUP_SET: {
        return slice_set_compare(a->set, b->set);
    }
    default:
        return 0;
    }
}
struct css_selector css_selector_clone(const struct css_selector *x) {
    struct css_selector copy = *x;
    copy.classes = slice_list_clone(copy.classes);
    return copy;
}
bool css_selector_equal(const struct css_selector *a, const struct css_selector *b) {
    return slice_option_equal(a->tag, b->tag) && slice_list_equal(a->classes, b->classes) && slice_option_equal(a->id, b->id);
}
int css_selector_compare(const struct css_selector *a, const struct css_selector *b) {
    int order = slice_option_compare(a->tag, b->tag);
    if (!order) order = slice_list_compare(a->classes, b->classes);
    return order ? order : slice_option_compare(a->id, b->id);
}
struct css_rule css_rule_clone(const struct css_rule *x) {
    struct css_rule copy = *x;
    copy.selector = css_selector_clone(&copy.selector);
    return copy;
}
bool css_rule_equal(const struct css_rule *a, const struct css_rule *b) {
    return css_selector_equal(&a->selector, &b->selector) && a->block == b->block && a->order == b->order;
}
int css_rule_compare(const struct css_rule *a, const struct css_rule *b) {
    int order = css_selector_compare(&a->selector, &b->selector);
    if (!order) order = (a->block > b->block) - (a->block < b->block);
    return order ? order : (a->order > b->order) - (a->order < b->order);
}
struct css_rule_list css_rule_list_clone(struct css_rule_list x) {
    struct css_rule_list copy = COPY(x);
    EACH (item, copy) *item = css_rule_clone(item);
    return copy;
}
bool css_rule_list_equal(struct css_rule_list a, struct css_rule_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(css_rule_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int css_rule_list_compare(struct css_rule_list a, struct css_rule_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = css_rule_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct css_sheet css_sheet_clone(const struct css_sheet *x) {
    struct css_sheet copy = *x;
    copy.names = slice_list_clone(copy.names);
    copy.name_ids = slice_size_map_clone(copy.name_ids);
    copy.blocks = size_slice_pair_list_list_clone(copy.blocks);
    copy.rules = css_rule_list_clone(copy.rules);
    copy.by_id = slice_size_list_map_clone(copy.by_id);
    copy.by_class = slice_size_list_map_clone(copy.by_class);
    copy.by_tag = slice_size_list_map_clone(copy.by_tag);
    return copy;
}
bool css_sheet_equal(const struct css_sheet *a, const struct css_sheet *b) {
    return slice_list_equal(a->names, b->names) && slice_size_map_equal(a->name_ids, b->name_ids) && size_slice_pair_list_list_equal(a->blocks, b->blocks) && css_rule_list_equal(a->rules, b->rules) && slice_size_list_map_equal(a->by_id, b->by_id) && slice_size_list_map_equal(a->by_class, b->by_class) && slice_size_list_map_equal(a->by_tag, b->by_tag) && a->next_order == b->next_order && a->bytes == b->bytes && a->declarations == b->declarations && bounds_equal(a->bounds, b->bounds);
}
int css_sheet_compare(const struct css_sheet *a, const struct css_sheet *b) {
    int order = slice_list_compare(a->names, b->names);
    if (!order) order = slice_size_map_compare(a->name_ids, b->name_ids);
    if (!order) order = size_slice_pair_list_list_compare(a->blocks, b->blocks);
    if (!order) order = css_rule_list_compare(a->rules, b->rules);
    if (!order) order = slice_size_list_map_compare(a->by_id, b->by_id);
    if (!order) order = slice_size_list_map_compare(a->by_class, b->by_class);
    if (!order) order = slice_size_list_map_compare(a->by_tag, b->by_tag);
    if (!order) order = (a->next_order > b->next_order) - (a->next_order < b->next_order);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    if (!order) order = (a->declarations > b->declarations) - (a->declarations < b->declarations);
    return order ? order : bounds_compare(a->bounds, b->bounds);
}
struct css_sheet css_sheet_default(void) {
    return (struct css_sheet){.bounds = bounds_default()};
}
struct svg_file_error svg_file_error_clone(const struct svg_file_error *x) {
    return *x;
}
bool svg_file_error_equal(const struct svg_file_error *a, const struct svg_file_error *b) {
    return a->line == b->line && slice_equal(a->message, b->message);
}
int svg_file_error_compare(const struct svg_file_error *a, const struct svg_file_error *b) {
    int order = (a->line > b->line) - (a->line < b->line);
    return order ? order : slice_compare(a->message, b->message);
}
struct natural natural_clone(const struct natural *x) {
    return *x;
}
bool natural_equal(const struct natural *a, const struct natural *b) {
    return f32_option_equal(a->width, b->width) && f32_option_equal(a->height, b->height) && f32_x4_option_equal(a->view_box, b->view_box);
}
int natural_compare(const struct natural *a, const struct natural *b) {
    int order = f32_option_compare(a->width, b->width);
    if (!order) order = f32_option_compare(a->height, b->height);
    return order ? order : f32_x4_option_compare(a->view_box, b->view_box);
}
struct svg_op svg_op_clone(const struct svg_op *x) {
    struct svg_op copy = *x;
    switch (copy.kind) {
    case SVG_OP_SET_STYLE:
        copy.set_style.patch = copy.set_style.patch ? BOX(style_props_clone(copy.set_style.patch)) : nullptr;
        break;
    case SVG_OP_SET_CHILDREN:
        copy.set_children.children = u32_list_clone(copy.set_children.children);
        break;
    default:
        break;
    }
    return copy;
}
bool svg_op_equal(const struct svg_op *a, const struct svg_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SVG_OP_CREATE_VIEW:
        return a->create_view.id == b->create_view.id && a->create_view.node_type == b->create_view.node_type;
    case SVG_OP_SET_PROP:
        return a->set_prop.id == b->set_prop.id && a->set_prop.prop == b->set_prop.prop && prop_value_equal(&a->set_prop.value, &b->set_prop.value);
    case SVG_OP_SET_STYLE:
        return a->set_style.id == b->set_style.id && (a->set_style.patch == b->set_style.patch || (a->set_style.patch && b->set_style.patch && style_props_equal(a->set_style.patch, b->set_style.patch)));
    case SVG_OP_SET_CHILDREN:
        return a->set_children.id == b->set_children.id && u32_list_equal(a->set_children.children, b->set_children.children);
    case SVG_OP_ATTACH_ROOT:
        return a->attach_root.id == b->attach_root.id;
    default:
        return true;
    }
}
int svg_op_compare(const struct svg_op *a, const struct svg_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SVG_OP_CREATE_VIEW: {
        int order = (a->create_view.id > b->create_view.id) - (a->create_view.id < b->create_view.id);
        return order ? order : (a->create_view.node_type > b->create_view.node_type) - (a->create_view.node_type < b->create_view.node_type);
    }
    case SVG_OP_SET_PROP: {
        int order = (a->set_prop.id > b->set_prop.id) - (a->set_prop.id < b->set_prop.id);
        if (!order) order = (a->set_prop.prop > b->set_prop.prop) - (a->set_prop.prop < b->set_prop.prop);
        return order ? order : prop_value_compare(&a->set_prop.value, &b->set_prop.value);
    }
    case SVG_OP_SET_STYLE: {
        int order = (a->set_style.id > b->set_style.id) - (a->set_style.id < b->set_style.id);
        return order ? order : (!a->set_style.patch || !b->set_style.patch ? !!a->set_style.patch - !!b->set_style.patch : style_props_compare(a->set_style.patch, b->set_style.patch));
    }
    case SVG_OP_SET_CHILDREN: {
        int order = (a->set_children.id > b->set_children.id) - (a->set_children.id < b->set_children.id);
        return order ? order : u32_list_compare(a->set_children.children, b->set_children.children);
    }
    case SVG_OP_ATTACH_ROOT: {
        return (a->attach_root.id > b->attach_root.id) - (a->attach_root.id < b->attach_root.id);
    }
    default:
        return 0;
    }
}
struct svg_op_list svg_op_list_clone(struct svg_op_list x) {
    struct svg_op_list copy = COPY(x);
    EACH (item, copy) *item = svg_op_clone(item);
    return copy;
}
bool svg_op_list_equal(struct svg_op_list a, struct svg_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(svg_op_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int svg_op_list_compare(struct svg_op_list a, struct svg_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = svg_op_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct document document_clone(const struct document *x) {
    struct document copy = *x;
    copy.ops = svg_op_list_clone(copy.ops);
    copy.warnings = slice_list_clone(copy.warnings);
    copy.fonts = bool_slice_pair_list_list_clone(copy.fonts);
    return copy;
}
bool document_equal(const struct document *a, const struct document *b) {
    return svg_op_list_equal(a->ops, b->ops) && a->root == b->root && a->svg == b->svg && natural_equal(&a->natural, &b->natural) && slice_list_equal(a->warnings, b->warnings) && a->text == b->text && bool_slice_pair_list_list_equal(a->fonts, b->fonts);
}
int document_compare(const struct document *a, const struct document *b) {
    int order = svg_op_list_compare(a->ops, b->ops);
    if (!order) order = (a->root > b->root) - (a->root < b->root);
    if (!order) order = (a->svg > b->svg) - (a->svg < b->svg);
    if (!order) order = natural_compare(&a->natural, &b->natural);
    if (!order) order = slice_list_compare(a->warnings, b->warnings);
    if (!order) order = (a->text > b->text) - (a->text < b->text);
    return order ? order : bool_slice_pair_list_list_compare(a->fonts, b->fonts);
}
struct svg_file_lower_lowerer svg_file_lower_lowerer_clone(const struct svg_file_lower_lowerer *x) {
    struct svg_file_lower_lowerer copy = *x;
    copy.ops = svg_op_list_clone(copy.ops);
    copy.warnings = slice_list_clone(copy.warnings);
    copy.sheet = css_sheet_clone(&copy.sheet);
    copy.fonts = bool_slice_pair_list_list_clone(copy.fonts);
    copy.font_ids = bool_slice_pair_list_u16_map_clone(copy.font_ids);
    return copy;
}
bool svg_file_lower_lowerer_equal(const struct svg_file_lower_lowerer *a, const struct svg_file_lower_lowerer *b) {
    return a->observe == b->observe && svg_op_list_equal(a->ops, b->ops) && a->next == b->next && slice_list_equal(a->warnings, b->warnings) && css_sheet_equal(&a->sheet, &b->sheet) && a->style_work == b->style_work && a->style_applied == b->style_applied && a->elements == b->elements && a->text == b->text && bool_slice_pair_list_list_equal(a->fonts, b->fonts) && bool_slice_pair_list_u16_map_equal(a->font_ids, b->font_ids);
}
int svg_file_lower_lowerer_compare(const struct svg_file_lower_lowerer *a, const struct svg_file_lower_lowerer *b) {
    int order = 0;
    if (!order) order = svg_op_list_compare(a->ops, b->ops);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = slice_list_compare(a->warnings, b->warnings);
    if (!order) order = css_sheet_compare(&a->sheet, &b->sheet);
    if (!order) order = (a->style_work > b->style_work) - (a->style_work < b->style_work);
    if (!order) order = (a->style_applied > b->style_applied) - (a->style_applied < b->style_applied);
    if (!order) order = (a->elements > b->elements) - (a->elements < b->elements);
    if (!order) order = (a->text > b->text) - (a->text < b->text);
    if (!order) order = bool_slice_pair_list_list_compare(a->fonts, b->fonts);
    return order ? order : bool_slice_pair_list_u16_map_compare(a->font_ids, b->font_ids);
}
struct lower_attr lower_attr_clone(const struct lower_attr *x) {
    return *x;
}
bool lower_attr_equal(const struct lower_attr *a, const struct lower_attr *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LOWER_ATTR_PROP:
        return a->prop.id == b->prop.id && prop_value_equal(&a->prop.value, &b->prop.value);
    case LOWER_ATTR_STYLE:
        return a->style.id == b->style.id && style_value_equal(&a->style.value, &b->style.value);
    default:
        return true;
    }
}
int lower_attr_compare(const struct lower_attr *a, const struct lower_attr *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LOWER_ATTR_PROP: {
        int order = (a->prop.id > b->prop.id) - (a->prop.id < b->prop.id);
        return order ? order : prop_value_compare(&a->prop.value, &b->prop.value);
    }
    case LOWER_ATTR_STYLE: {
        int order = (a->style.id > b->style.id) - (a->style.id < b->style.id);
        return order ? order : style_value_compare(&a->style.value, &b->style.value);
    }
    default:
        return 0;
    }
}
struct event event_clone(const struct event *x) {
    struct event copy = *x;
    switch (copy.kind) {
    case EVENT_START:
        copy.start.attrs = slice_slice_pair_list_clone(copy.start.attrs);
        break;
    default:
        break;
    }
    return copy;
}
bool event_equal(const struct event *a, const struct event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EVENT_START:
        return slice_equal(a->start.name, b->start.name) && slice_slice_pair_list_equal(a->start.attrs, b->start.attrs) && a->start.empty == b->start.empty && a->start.line == b->start.line;
    case EVENT_END:
        return slice_equal(a->end.name, b->end.name) && a->end.line == b->end.line;
    case EVENT_TEXT:
        return slice_equal(a->text, b->text);
    default:
        return true;
    }
}
int event_compare(const struct event *a, const struct event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EVENT_START: {
        int order = slice_compare(a->start.name, b->start.name);
        if (!order) order = slice_slice_pair_list_compare(a->start.attrs, b->start.attrs);
        if (!order) order = (a->start.empty > b->start.empty) - (a->start.empty < b->start.empty);
        return order ? order : (a->start.line > b->start.line) - (a->start.line < b->start.line);
    }
    case EVENT_END: {
        int order = slice_compare(a->end.name, b->end.name);
        return order ? order : (a->end.line > b->end.line) - (a->end.line < b->end.line);
    }
    case EVENT_TEXT: {
        return slice_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct event_list event_list_clone(struct event_list x) {
    struct event_list copy = COPY(x);
    EACH (item, copy) *item = event_clone(item);
    return copy;
}
bool event_list_equal(struct event_list a, struct event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(event_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int event_list_compare(struct event_list a, struct event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = event_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct xml_tokens xml_tokens_clone(const struct xml_tokens *x) {
    struct xml_tokens copy = *x;
    copy.events = event_list_clone(copy.events);
    return copy;
}
bool xml_tokens_equal(const struct xml_tokens *a, const struct xml_tokens *b) {
    return event_list_equal(a->events, b->events) && a->has_doctype == b->has_doctype && a->has_cdata == b->has_cdata;
}
int xml_tokens_compare(const struct xml_tokens *a, const struct xml_tokens *b) {
    int order = event_list_compare(a->events, b->events);
    if (!order) order = (a->has_doctype > b->has_doctype) - (a->has_doctype < b->has_doctype);
    return order ? order : (a->has_cdata > b->has_cdata) - (a->has_cdata < b->has_cdata);
}
struct tokenizer tokenizer_clone(const struct tokenizer *x) {
    struct tokenizer copy = *x;
    copy.out = event_list_clone(copy.out);
    copy.open = slice_size_pair_list_clone(copy.open);
    return copy;
}
bool tokenizer_equal(const struct tokenizer *a, const struct tokenizer *b) {
    return slice_equal(a->src, b->src) && a->at == b->at && a->line == b->line && event_list_equal(a->out, b->out) && slice_size_pair_list_equal(a->open, b->open) && a->has_doctype == b->has_doctype && a->has_cdata == b->has_cdata && a->root_seen == b->root_seen && a->style_left == b->style_left;
}
int tokenizer_compare(const struct tokenizer *a, const struct tokenizer *b) {
    int order = slice_compare(a->src, b->src);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = event_list_compare(a->out, b->out);
    if (!order) order = slice_size_pair_list_compare(a->open, b->open);
    if (!order) order = (a->has_doctype > b->has_doctype) - (a->has_doctype < b->has_doctype);
    if (!order) order = (a->has_cdata > b->has_cdata) - (a->has_cdata < b->has_cdata);
    if (!order) order = (a->root_seen > b->root_seen) - (a->root_seen < b->root_seen);
    return order ? order : (a->style_left > b->style_left) - (a->style_left < b->style_left);
}
struct css_selector_option css_selector_option_clone(struct css_selector_option x) {
    struct css_selector_option copy = x;
    if (copy.some) copy.value = css_selector_clone(&copy.value);
    return copy;
}
bool css_selector_option_equal(struct css_selector_option a, struct css_selector_option b) {
    return a.some == b.some && (!a.some || css_selector_equal(&a.value, &b.value));
}
int css_selector_option_compare(struct css_selector_option a, struct css_selector_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return css_selector_compare(&a.value, &b.value);
}
