// Copies, equality and order of the types of lower.h.
#include "lower.h"

struct a11y_visibility a11y_visibility_clone(const struct a11y_visibility *x) {
    struct a11y_visibility copy = *x;
    switch (copy.kind) {
    case A11Y_VISIBILITY_CONDITIONAL:
        copy.conditional = expr_clone(&copy.conditional);
        break;
    default:
        break;
    }
    return copy;
}
bool a11y_visibility_equal(const struct a11y_visibility *a, const struct a11y_visibility *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case A11Y_VISIBILITY_CONDITIONAL:
        return expr_equal(&a->conditional, &b->conditional);
    default:
        return true;
    }
}
int a11y_visibility_compare(const struct a11y_visibility *a, const struct a11y_visibility *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case A11Y_VISIBILITY_CONDITIONAL: {
        return expr_compare(&a->conditional, &b->conditional);
    }
    default:
        return 0;
    }
}
struct access_actions_names access_actions_names_clone(const struct access_actions_names *x) {
    return *x;
}
bool access_actions_names_equal(const struct access_actions_names *a, const struct access_actions_names *b) {
    return slice_equal(a->attr, b->attr) && slice_equal(a->targets, b->targets) && slice_equal(a->target, b->target) && slice_equal(a->example, b->example) && a->one == b->one;
}
int access_actions_names_compare(const struct access_actions_names *a, const struct access_actions_names *b) {
    int order = slice_compare(a->attr, b->attr);
    if (!order) order = slice_compare(a->targets, b->targets);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->example, b->example);
    return order ? order : (a->one > b->one) - (a->one < b->one);
}
struct access_actions_branch access_actions_branch_clone(const struct access_actions_branch *x) {
    return *x;
}
bool access_actions_branch_equal(const struct access_actions_branch *a, const struct access_actions_branch *b) {
    return syntax_span_equal(a->at, b->at) && a->arm == b->arm && a->repeats == b->repeats;
}
int access_actions_branch_compare(const struct access_actions_branch *a, const struct access_actions_branch *b) {
    int order = syntax_span_compare(a->at, b->at);
    if (!order) order = (a->arm > b->arm) - (a->arm < b->arm);
    return order ? order : (a->repeats > b->repeats) - (a->repeats < b->repeats);
}
struct access_actions_branch_list access_actions_branch_list_clone(struct access_actions_branch_list x) {
    struct access_actions_branch_list copy = COPY(x);
    return copy;
}
bool access_actions_branch_list_equal(struct access_actions_branch_list a, struct access_actions_branch_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(access_actions_branch_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int access_actions_branch_list_compare(struct access_actions_branch_list a, struct access_actions_branch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = access_actions_branch_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct access_actions_target access_actions_target_clone(const struct access_actions_target *x) {
    struct access_actions_target copy = *x;
    copy.path = access_actions_branch_list_clone(copy.path);
    return copy;
}
bool access_actions_target_equal(const struct access_actions_target *a, const struct access_actions_target *b) {
    return access_actions_branch_list_equal(a->path, b->path) && slice_option_equal(a->of, b->of);
}
int access_actions_target_compare(const struct access_actions_target *a, const struct access_actions_target *b) {
    int order = access_actions_branch_list_compare(a->path, b->path);
    return order ? order : slice_option_compare(a->of, b->of);
}
struct access_actions_owner access_actions_owner_clone(const struct access_actions_owner *x) {
    struct access_actions_owner copy = *x;
    copy.path = access_actions_branch_list_clone(copy.path);
    return copy;
}
bool access_actions_owner_equal(const struct access_actions_owner *a, const struct access_actions_owner *b) {
    return (a->names == b->names || (a->names && b->names && access_actions_names_equal(a->names, b->names))) && access_actions_branch_list_equal(a->path, b->path) && a->instance == b->instance && (a->attr == b->attr || (a->attr && b->attr && ast_attr_equal(a->attr, b->attr)));
}
int access_actions_owner_compare(const struct access_actions_owner *a, const struct access_actions_owner *b) {
    int order = (!a->names || !b->names ? !!a->names - !!b->names : access_actions_names_compare(a->names, b->names));
    if (!order) order = access_actions_branch_list_compare(a->path, b->path);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : (!a->attr || !b->attr ? !!a->attr - !!b->attr : ast_attr_compare(a->attr, b->attr));
}
struct access_actions_uses access_actions_uses_clone(const struct access_actions_uses *x) {
    return *x;
}
bool access_actions_uses_equal(const struct access_actions_uses *a, const struct access_actions_uses *b) {
    return syntax_span_option_equal(a->actions, b->actions) && syntax_span_option_equal(a->details, b->details) && syntax_span_option_equal(a->marks, b->marks) && syntax_span_option_equal(a->suggestions, b->suggestions);
}
int access_actions_uses_compare(const struct access_actions_uses *a, const struct access_actions_uses *b) {
    int order = syntax_span_option_compare(a->actions, b->actions);
    if (!order) order = syntax_span_option_compare(a->details, b->details);
    if (!order) order = syntax_span_option_compare(a->marks, b->marks);
    return order ? order : syntax_span_option_compare(a->suggestions, b->suggestions);
}
struct control_part control_part_clone(const struct control_part *x) {
    return *x;
}
bool control_part_equal(const struct control_part *a, const struct control_part *b) {
    return syntax_span_equal(a->node, b->node) && syntax_span_equal(a->mark, b->mark) && slice_equal(a->part, b->part) && slice_equal(a->component, b->component) && a->control == b->control;
}
int control_part_compare(const struct control_part *a, const struct control_part *b) {
    int order = syntax_span_compare(a->node, b->node);
    if (!order) order = syntax_span_compare(a->mark, b->mark);
    if (!order) order = slice_compare(a->part, b->part);
    if (!order) order = slice_compare(a->component, b->component);
    return order ? order : (a->control > b->control) - (a->control < b->control);
}
struct anatomy_described anatomy_described_clone(const struct anatomy_described *x) {
    struct anatomy_described copy = *x;
    copy.parts = slice_slice_list_bool_triple_list_clone(copy.parts);
    copy.variants = slice_slice_list_pair_list_clone(copy.variants);
    copy.chain = slice_slice_slice_pair_list_pair_list_clone(copy.chain);
    return copy;
}
bool anatomy_described_equal(const struct anatomy_described *a, const struct anatomy_described *b) {
    return slice_slice_list_bool_triple_list_equal(a->parts, b->parts) && slice_slice_list_pair_list_equal(a->variants, b->variants) && a->library == b->library && slice_slice_slice_pair_list_pair_list_equal(a->chain, b->chain);
}
int anatomy_described_compare(const struct anatomy_described *a, const struct anatomy_described *b) {
    int order = slice_slice_list_bool_triple_list_compare(a->parts, b->parts);
    if (!order) order = slice_slice_list_pair_list_compare(a->variants, b->variants);
    if (!order) order = (a->library > b->library) - (a->library < b->library);
    return order ? order : slice_slice_slice_pair_list_pair_list_compare(a->chain, b->chain);
}
struct lower_error_list lower_error_list_clone(struct lower_error_list x) {
    struct lower_error_list copy = COPY(x);
    return copy;
}
bool lower_error_list_equal(struct lower_error_list a, struct lower_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_error_list_compare(struct lower_error_list a, struct lower_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct controls controls_clone(const struct controls *x) {
    struct controls copy = *x;
    copy.refused = lower_error_list_clone(copy.refused);
    copy.buttons = lower_error_list_clone(copy.buttons);
    return copy;
}
bool controls_equal(const struct controls *a, const struct controls *b) {
    return lower_error_list_equal(a->refused, b->refused) && lower_error_list_equal(a->buttons, b->buttons);
}
int controls_compare(const struct controls *a, const struct controls *b) {
    int order = lower_error_list_compare(a->refused, b->refused);
    return order ? order : lower_error_list_compare(a->buttons, b->buttons);
}
struct buttons buttons_clone(const struct buttons *x) {
    struct buttons copy = *x;
    copy.states = slice_list_clone(copy.states);
    copy.derives = ast_binding_list_clone(copy.derives);
    copy.labels = slice_expr_ref_slice_list_pair_option_map_clone(copy.labels);
    return copy;
}
bool buttons_equal(const struct buttons *a, const struct buttons *b) {
    return slice_equal(a->comp, b->comp) && slice_list_equal(a->states, b->states) && ast_binding_list_equal(a->derives, b->derives) && slice_expr_ref_slice_list_pair_option_map_equal(a->labels, b->labels);
}
int buttons_compare(const struct buttons *a, const struct buttons *b) {
    int order = slice_compare(a->comp, b->comp);
    if (!order) order = slice_list_compare(a->states, b->states);
    if (!order) order = ast_binding_list_compare(a->derives, b->derives);
    return order ? order : slice_expr_ref_slice_list_pair_option_map_compare(a->labels, b->labels);
}
struct platform_source platform_source_clone(const struct platform_source *x) {
    return *x;
}
bool platform_source_equal(const struct platform_source *a, const struct platform_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PLATFORM_SOURCE_VIEW:
        return a->view == b->view;
    case PLATFORM_SOURCE_SLOT:
        return a->slot == b->slot;
    case PLATFORM_SOURCE_APP:
        return (a->app == b->app || (a->app && b->app && ast_component_equal(a->app, b->app)));
    default:
        return true;
    }
}
int platform_source_compare(const struct platform_source *a, const struct platform_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLATFORM_SOURCE_VIEW: {
        return (a->view > b->view) - (a->view < b->view);
    }
    case PLATFORM_SOURCE_SLOT: {
        return (a->slot > b->slot) - (a->slot < b->slot);
    }
    case PLATFORM_SOURCE_APP: {
        return (!a->app || !b->app ? !!a->app - !!b->app : ast_component_compare(a->app, b->app));
    }
    default:
        return 0;
    }
}
struct platform_found platform_found_clone(const struct platform_found *x) {
    struct platform_found copy = *x;
    copy.reads = syntax_span_list_clone(copy.reads);
    copy.states = slice_list_clone(copy.states);
    copy.params = slice_size_pair_list_clone(copy.params);
    return copy;
}
bool platform_found_equal(const struct platform_found *a, const struct platform_found *b) {
    return syntax_span_list_equal(a->reads, b->reads) && slice_list_equal(a->states, b->states) && slice_size_pair_list_equal(a->params, b->params);
}
int platform_found_compare(const struct platform_found *a, const struct platform_found *b) {
    int order = syntax_span_list_compare(a->reads, b->reads);
    if (!order) order = slice_list_compare(a->states, b->states);
    return order ? order : slice_size_pair_list_compare(a->params, b->params);
}
struct platform_summary platform_summary_clone(const struct platform_summary *x) {
    struct platform_summary copy = *x;
    copy.reads = size_list_clone(copy.reads);
    copy.returns = size_list_clone(copy.returns);
    return copy;
}
bool platform_summary_equal(const struct platform_summary *a, const struct platform_summary *b) {
    return slice_equal(a->name, b->name) && size_list_equal(a->reads, b->reads) && size_list_equal(a->returns, b->returns);
}
int platform_summary_compare(const struct platform_summary *a, const struct platform_summary *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = size_list_compare(a->reads, b->reads);
    return order ? order : size_list_compare(a->returns, b->returns);
}
struct platform_summary_list platform_summary_list_clone(struct platform_summary_list x) {
    struct platform_summary_list copy = COPY(x);
    EACH (item, copy) *item = platform_summary_clone(item);
    return copy;
}
bool platform_summary_list_equal(struct platform_summary_list a, struct platform_summary_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(platform_summary_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int platform_summary_list_compare(struct platform_summary_list a, struct platform_summary_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = platform_summary_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scan scan_clone(const struct scan *x) {
    struct scan copy = *x;
    copy.fns = platform_summary_list_clone(copy.fns);
    return copy;
}
bool scan_equal(const struct scan *a, const struct scan *b) {
    return platform_summary_list_equal(a->fns, b->fns);
}
int scan_compare(const struct scan *a, const struct scan *b) {
    return platform_summary_list_compare(a->fns, b->fns);
}
struct platform_cx platform_cx_clone(const struct platform_cx *x) {
    struct platform_cx copy = *x;
    copy.actions = slice_list_clone(copy.actions);
    return copy;
}
bool platform_cx_equal(const struct platform_cx *a, const struct platform_cx *b) {
    return (a->scan == b->scan || (a->scan && b->scan && scan_equal(a->scan, b->scan))) && slice_list_equal(a->actions, b->actions) && (a->found == b->found || (a->found && b->found && platform_found_equal(a->found, b->found)));
}
int platform_cx_compare(const struct platform_cx *a, const struct platform_cx *b) {
    int order = (!a->scan || !b->scan ? !!a->scan - !!b->scan : scan_compare(a->scan, b->scan));
    if (!order) order = slice_list_compare(a->actions, b->actions);
    return order ? order : (!a->found || !b->found ? !!a->found - !!b->found : platform_found_compare(a->found, b->found));
}
struct lower_slot_row lower_slot_row_clone(const struct lower_slot_row *x) {
    return *x;
}
bool lower_slot_row_equal(const struct lower_slot_row *a, const struct lower_slot_row *b) {
    return slice_equal(a->row, b->row) && slice_equal(a->value, b->value) && syntax_span_equal(a->span, b->span);
}
int lower_slot_row_compare(const struct lower_slot_row *a, const struct lower_slot_row *b) {
    int order = slice_compare(a->row, b->row);
    if (!order) order = slice_compare(a->value, b->value);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct assert_item assert_item_clone(const struct assert_item *x) {
    return *x;
}
bool assert_item_equal(const struct assert_item *a, const struct assert_item *b) {
    return syntax_span_equal(a->span, b->span) && plan_code_equal(a->lhs, b->lhs) && plan_code_option_equal(a->rhs, b->rhs);
}
int assert_item_compare(const struct assert_item *a, const struct assert_item *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = plan_code_compare(a->lhs, b->lhs);
    return order ? order : plan_code_option_compare(a->rhs, b->rhs);
}
struct route_pages_item route_pages_item_clone(const struct route_pages_item *x) {
    return *x;
}
bool route_pages_item_equal(const struct route_pages_item *a, const struct route_pages_item *b) {
    return slice_equal(a->route_name, b->route_name) && slice_equal(a->pattern, b->pattern) && syntax_span_equal(a->span, b->span) && plan_code_equal(a->code, b->code);
}
int route_pages_item_compare(const struct route_pages_item *a, const struct route_pages_item *b) {
    int order = slice_compare(a->route_name, b->route_name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : plan_code_compare(a->code, b->code);
}
struct atoms_declared atoms_declared_clone(const struct atoms_declared *x) {
    struct atoms_declared copy = *x;
    copy.paint = slice_json_list_pair_list_clone(copy.paint);
    return copy;
}
bool atoms_declared_equal(const struct atoms_declared *a, const struct atoms_declared *b) {
    return json_equal(a->row, b->row) && slice_json_list_pair_list_equal(a->paint, b->paint);
}
int atoms_declared_compare(const struct atoms_declared *a, const struct atoms_declared *b) {
    int order = json_compare(a->row, b->row);
    return order ? order : slice_json_list_pair_list_compare(a->paint, b->paint);
}
struct atom_style atom_style_clone(const struct atom_style *x) {
    struct atom_style copy = *x;
    copy.paint = slice_json_list_pair_list_clone(copy.paint);
    return copy;
}
bool atom_style_equal(const struct atom_style *a, const struct atom_style *b) {
    return slice_json_list_pair_list_equal(a->paint, b->paint) && slice_option_equal(a->padding, b->padding) && slice_option_equal(a->icon_size, b->icon_size) && slice_option_equal(a->gap, b->gap) && f64_syntax_span_pair_option_equal(a->border_width, b->border_width) && bool_syntax_span_pair_option_equal(a->border_style, b->border_style);
}
int atom_style_compare(const struct atom_style *a, const struct atom_style *b) {
    int order = slice_json_list_pair_list_compare(a->paint, b->paint);
    if (!order) order = slice_option_compare(a->padding, b->padding);
    if (!order) order = slice_option_compare(a->icon_size, b->icon_size);
    if (!order) order = slice_option_compare(a->gap, b->gap);
    if (!order) order = f64_syntax_span_pair_option_compare(a->border_width, b->border_width);
    return order ? order : bool_syntax_span_pair_option_compare(a->border_style, b->border_style);
}
struct svg_images svg_images_clone(const struct svg_images *x) {
    struct svg_images copy = *x;
    copy.paths = slice_list_clone(copy.paths);
    copy.direct = slice_bool_map_clone(copy.direct);
    return copy;
}
bool svg_images_equal(const struct svg_images *a, const struct svg_images *b) {
    return slice_list_equal(a->paths, b->paths) && slice_bool_map_equal(a->direct, b->direct);
}
int svg_images_compare(const struct svg_images *a, const struct svg_images *b) {
    int order = slice_list_compare(a->paths, b->paths);
    return order ? order : slice_bool_map_compare(a->direct, b->direct);
}
struct lower_bundled_scope lower_bundled_scope_clone(const struct lower_bundled_scope *x) {
    struct lower_bundled_scope copy = *x;
    copy.items = slice_expr_list_pair_list_clone(copy.items);
    return copy;
}
bool lower_bundled_scope_equal(const struct lower_bundled_scope *a, const struct lower_bundled_scope *b) {
    return (a->component == b->component || (a->component && b->component && ast_component_equal(a->component, b->component))) && slice_expr_list_pair_list_equal(a->items, b->items);
}
int lower_bundled_scope_compare(const struct lower_bundled_scope *a, const struct lower_bundled_scope *b) {
    int order = (!a->component || !b->component ? !!a->component - !!b->component : ast_component_compare(a->component, b->component));
    return order ? order : slice_expr_list_pair_list_compare(a->items, b->items);
}
struct bare bare_clone(const struct bare *x) {
    return *x;
}
bool bare_equal(const struct bare *a, const struct bare *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BARE_DROPS:
        return slice_equal(a->drops, b->drops);
    default:
        return true;
    }
}
int bare_compare(const struct bare *a, const struct bare *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BARE_DROPS: {
        return slice_compare(a->drops, b->drops);
    }
    default:
        return 0;
    }
}
struct naming naming_clone(const struct naming *x) {
    struct naming copy = *x;
    copy.rows = ast_attr_list_clone(copy.rows);
    return copy;
}
bool naming_equal(const struct naming *a, const struct naming *b) {
    return a->node == b->node && u32_option_u32_pair_equal(a->instance, b->instance) && ast_attr_list_equal(a->rows, b->rows);
}
int naming_compare(const struct naming *a, const struct naming *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = u32_option_u32_pair_compare(a->instance, b->instance);
    return order ? order : ast_attr_list_compare(a->rows, b->rows);
}
struct split split_clone(const struct split *x) {
    struct split copy = *x;
    copy.rows = ast_attr_list_clone(copy.rows);
    copy.own = ast_attr_list_option_clone(copy.own);
    return copy;
}
bool split_equal(const struct split *a, const struct split *b) {
    return ast_attr_list_equal(a->rows, b->rows) && slice_option_equal(a->id, b->id) && ast_attr_list_option_equal(a->own, b->own);
}
int split_compare(const struct split *a, const struct split *b) {
    int order = ast_attr_list_compare(a->rows, b->rows);
    if (!order) order = slice_option_compare(a->id, b->id);
    return order ? order : ast_attr_list_option_compare(a->own, b->own);
}
struct window_margin window_margin_clone(struct window_margin x) {
    return x;
}
bool window_margin_equal(struct window_margin a, struct window_margin b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case WINDOW_MARGIN_POINTS:
        return a.points == b.points;
    default:
        return true;
    }
}
int window_margin_compare(struct window_margin a, struct window_margin b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case WINDOW_MARGIN_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    default:
        return 0;
    }
}
struct context_key context_key_clone(struct context_key x) {
    return x;
}
bool context_key_equal(struct context_key a, struct context_key b) {
    return a.popover_child == b.popover_child && a.a11y_merged == b.a11y_merged;
}
int context_key_compare(struct context_key a, struct context_key b) {
    int order = (a.popover_child > b.popover_child) - (a.popover_child < b.popover_child);
    return order ? order : (a.a11y_merged > b.a11y_merged) - (a.a11y_merged < b.a11y_merged);
}
struct compiled_def compiled_def_clone(const struct compiled_def *x) {
    struct compiled_def copy = *x;
    copy.props = u32_option_list_clone(copy.props);
    copy.action_props = u32_option_list_clone(copy.action_props);
    copy.slots = u32_list_clone(copy.slots);
    copy.local_actions = u32_list_clone(copy.local_actions);
    copy.derives = size_list_clone(copy.derives);
    return copy;
}
bool compiled_def_equal(const struct compiled_def *a, const struct compiled_def *b) {
    return a->id == b->id && a->ci == b->ci && a->arm == b->arm && a->instance == b->instance && context_key_equal(a->context, b->context) && u32_option_equal(a->group, b->group) && u32_option_list_equal(a->props, b->props) && u32_option_list_equal(a->action_props, b->action_props) && u32_list_equal(a->slots, b->slots) && u32_list_equal(a->local_actions, b->local_actions) && a->framed == b->framed && size_list_equal(a->derives, b->derives) && (a->component == b->component || (a->component && b->component && ast_component_equal(a->component, b->component)));
}
int compiled_def_compare(const struct compiled_def *a, const struct compiled_def *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = (a->ci > b->ci) - (a->ci < b->ci);
    if (!order) order = (a->arm > b->arm) - (a->arm < b->arm);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    if (!order) order = context_key_compare(a->context, b->context);
    if (!order) order = u32_option_compare(a->group, b->group);
    if (!order) order = u32_option_list_compare(a->props, b->props);
    if (!order) order = u32_option_list_compare(a->action_props, b->action_props);
    if (!order) order = u32_list_compare(a->slots, b->slots);
    if (!order) order = u32_list_compare(a->local_actions, b->local_actions);
    if (!order) order = (a->framed > b->framed) - (a->framed < b->framed);
    if (!order) order = size_list_compare(a->derives, b->derives);
    return order ? order : (!a->component || !b->component ? !!a->component - !!b->component : ast_component_compare(a->component, b->component));
}
struct mappings mappings_clone(const struct mappings *x) {
    struct mappings copy = *x;
    copy.slots = u32_list_clone(copy.slots);
    copy.derives = u32_list_clone(copy.derives);
    copy.actions = u32_list_clone(copy.actions);
    copy.resources = u32_list_clone(copy.resources);
    copy.slot_names = slice_size_size_result_map_clone(copy.slot_names);
    copy.action_names = slice_size_map_clone(copy.action_names);
    copy.action_prop_types = size_size_map_clone(copy.action_prop_types);
    copy.active = size_u32_option_list_u32_option_triple_clone(&copy.active);
    return copy;
}
bool mappings_equal(const struct mappings *a, const struct mappings *b) {
    return (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && u32_list_equal(a->slots, b->slots) && u32_list_equal(a->derives, b->derives) && u32_list_equal(a->actions, b->actions) && u32_list_equal(a->resources, b->resources) && slice_size_size_result_map_equal(a->slot_names, b->slot_names) && slice_size_map_equal(a->action_names, b->action_names) && size_size_map_equal(a->action_prop_types, b->action_prop_types) && size_u32_option_list_u32_option_triple_equal(&a->active, &b->active);
}
int mappings_compare(const struct mappings *a, const struct mappings *b) {
    int order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = u32_list_compare(a->slots, b->slots);
    if (!order) order = u32_list_compare(a->derives, b->derives);
    if (!order) order = u32_list_compare(a->actions, b->actions);
    if (!order) order = u32_list_compare(a->resources, b->resources);
    if (!order) order = slice_size_size_result_map_compare(a->slot_names, b->slot_names);
    if (!order) order = slice_size_map_compare(a->action_names, b->action_names);
    if (!order) order = size_size_map_compare(a->action_prop_types, b->action_prop_types);
    return order ? order : size_u32_option_list_u32_option_triple_compare(&a->active, &b->active);
}
struct slice_context_key_pair_compiled_def_map slice_context_key_pair_compiled_def_map_clone(struct slice_context_key_pair_compiled_def_map x) {
    struct slice_context_key_pair_compiled_def_map copy = COPY(x);
    EACH (item, copy) {
        item->value = compiled_def_clone(&item->value);
    }
    return copy;
}
bool slice_context_key_pair_compiled_def_map_equal(struct slice_context_key_pair_compiled_def_map a, struct slice_context_key_pair_compiled_def_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_context_key_pair_equal(a.at[i].key, b.at[i].key) && compiled_def_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_context_key_pair_compiled_def_map_compare(struct slice_context_key_pair_compiled_def_map a, struct slice_context_key_pair_compiled_def_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_context_key_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = compiled_def_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_bool_triple_context_key_map slice_syntax_span_bool_triple_context_key_map_clone(struct slice_syntax_span_bool_triple_context_key_map x) {
    struct slice_syntax_span_bool_triple_context_key_map copy = COPY(x);
    return copy;
}
bool slice_syntax_span_bool_triple_context_key_map_equal(struct slice_syntax_span_bool_triple_context_key_map a, struct slice_syntax_span_bool_triple_context_key_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_span_bool_triple_equal(&a.at[i].key, &b.at[i].key) && context_key_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_bool_triple_context_key_map_compare(struct slice_syntax_span_bool_triple_context_key_map a, struct slice_syntax_span_bool_triple_context_key_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_span_bool_triple_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = context_key_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_parents_pair_parents_map slice_parents_pair_parents_map_clone(struct slice_parents_pair_parents_map x) {
    struct slice_parents_pair_parents_map copy = COPY(x);
    return copy;
}
bool slice_parents_pair_parents_map_equal(struct slice_parents_pair_parents_map a, struct slice_parents_pair_parents_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_parents_pair_equal(a.at[i].key, b.at[i].key) && parents_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_parents_pair_parents_map_compare(struct slice_parents_pair_parents_map a, struct slice_parents_pair_parents_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_parents_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = parents_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_mappings_map u32_mappings_map_clone(struct u32_mappings_map x) {
    struct u32_mappings_map copy = COPY(x);
    EACH (item, copy) {
        item->value = mappings_clone(&item->value);
    }
    return copy;
}
bool u32_mappings_map_equal(struct u32_mappings_map a, struct u32_mappings_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && mappings_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_mappings_map_compare(struct u32_mappings_map a, struct u32_mappings_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = mappings_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compiled compiled_clone(const struct compiled *x) {
    struct compiled copy = *x;
    copy.defs = slice_context_key_pair_compiled_def_map_clone(copy.defs);
    copy.site_contexts = slice_syntax_span_bool_triple_context_key_map_clone(copy.site_contexts);
    copy.fill_parents = slice_parents_pair_parents_map_clone(copy.fill_parents);
    copy.active_props = u32_option_list_clone(copy.active_props);
    copy.active_action_prop_types = size_size_map_clone(copy.active_action_prop_types);
    copy.mappings = u32_mappings_map_clone(copy.mappings);
    return copy;
}
bool compiled_equal(const struct compiled *a, const struct compiled *b) {
    return slice_context_key_pair_compiled_def_map_equal(a->defs, b->defs) && slice_syntax_span_bool_triple_context_key_map_equal(a->site_contexts, b->site_contexts) && slice_parents_pair_parents_map_equal(a->fill_parents, b->fill_parents) && a->active_component == b->active_component && u32_option_list_equal(a->active_props, b->active_props) && size_size_map_equal(a->active_action_prop_types, b->active_action_prop_types) && u32_option_equal(a->active_instance, b->active_instance) && u32_option_equal(a->active_def, b->active_def) && u32_mappings_map_equal(a->mappings, b->mappings);
}
int compiled_compare(const struct compiled *a, const struct compiled *b) {
    int order = slice_context_key_pair_compiled_def_map_compare(a->defs, b->defs);
    if (!order) order = slice_syntax_span_bool_triple_context_key_map_compare(a->site_contexts, b->site_contexts);
    if (!order) order = slice_parents_pair_parents_map_compare(a->fill_parents, b->fill_parents);
    if (!order) order = (a->active_component > b->active_component) - (a->active_component < b->active_component);
    if (!order) order = u32_option_list_compare(a->active_props, b->active_props);
    if (!order) order = size_size_map_compare(a->active_action_prop_types, b->active_action_prop_types);
    if (!order) order = u32_option_compare(a->active_instance, b->active_instance);
    if (!order) order = u32_option_compare(a->active_def, b->active_def);
    return order ? order : u32_mappings_map_compare(a->mappings, b->mappings);
}
struct site_step site_step_clone(const struct site_step *x) {
    struct site_step copy = *x;
    switch (copy.kind) {
    case SITE_STEP_INLINE:
        copy.inline_.names = slice_set_clone(copy.inline_.names);
        break;
    default:
        break;
    }
    return copy;
}
bool site_step_equal(const struct site_step *a, const struct site_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SITE_STEP_INLINE:
        return slice_set_equal(a->inline_.names, b->inline_.names) && a->inline_.nested == b->inline_.nested;
    default:
        return true;
    }
}
int site_step_compare(const struct site_step *a, const struct site_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SITE_STEP_INLINE: {
        int order = slice_set_compare(a->inline_.names, b->inline_.names);
        return order ? order : (a->inline_.nested > b->inline_.nested) - (a->inline_.nested < b->inline_.nested);
    }
    default:
        return 0;
    }
}
struct slice_context_key_pair_set slice_context_key_pair_set_clone(struct slice_context_key_pair_set x) {
    struct slice_context_key_pair_set copy = COPY(x);
    return copy;
}
bool slice_context_key_pair_set_equal(struct slice_context_key_pair_set a, struct slice_context_key_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_context_key_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_context_key_pair_set_compare(struct slice_context_key_pair_set a, struct slice_context_key_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_context_key_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct components_admit_prepared components_admit_prepared_clone(const struct components_admit_prepared *x) {
    struct components_admit_prepared copy = *x;
    copy.types = types_option_clone(copy.types);
    copy.expanded = expanded_clone(&copy.expanded);
    copy.called = ast_component_list_clone(copy.called);
    copy.defs = slice_context_key_pair_set_clone(copy.defs);
    copy.site_contexts = slice_syntax_span_bool_triple_context_key_map_clone(copy.site_contexts);
    copy.a11y_templates = slice_expr_option_map_clone(copy.a11y_templates);
    return copy;
}
bool components_admit_prepared_equal(const struct components_admit_prepared *a, const struct components_admit_prepared *b) {
    return types_option_equal(a->types, b->types) && expanded_equal(&a->expanded, &b->expanded) && ast_component_list_equal(a->called, b->called) && slice_context_key_pair_set_equal(a->defs, b->defs) && slice_syntax_span_bool_triple_context_key_map_equal(a->site_contexts, b->site_contexts) && slice_expr_option_map_equal(a->a11y_templates, b->a11y_templates);
}
int components_admit_prepared_compare(const struct components_admit_prepared *a, const struct components_admit_prepared *b) {
    int order = types_option_compare(a->types, b->types);
    if (!order) order = expanded_compare(&a->expanded, &b->expanded);
    if (!order) order = ast_component_list_compare(a->called, b->called);
    if (!order) order = slice_context_key_pair_set_compare(a->defs, b->defs);
    if (!order) order = slice_syntax_span_bool_triple_context_key_map_compare(a->site_contexts, b->site_contexts);
    return order ? order : slice_expr_option_map_compare(a->a11y_templates, b->a11y_templates);
}
struct component_census component_census_clone(const struct component_census *x) {
    struct component_census copy = *x;
    copy.context_counts = slice_size_map_clone(copy.context_counts);
    copy.final_defs = slice_list_clone(copy.final_defs);
    return copy;
}
bool component_census_equal(const struct component_census *a, const struct component_census *b) {
    return slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span) && a->stage == b->stage && slice_option_equal(a->rejection_reason, b->rejection_reason) && slice_size_map_equal(a->context_counts, b->context_counts) && slice_list_equal(a->final_defs, b->final_defs) && a->remaining_inline_uses == b->remaining_inline_uses;
}
int component_census_compare(const struct component_census *a, const struct component_census *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->stage > b->stage) - (a->stage < b->stage);
    if (!order) order = slice_option_compare(a->rejection_reason, b->rejection_reason);
    if (!order) order = slice_size_map_compare(a->context_counts, b->context_counts);
    if (!order) order = slice_list_compare(a->final_defs, b->final_defs);
    return order ? order : (a->remaining_inline_uses > b->remaining_inline_uses) - (a->remaining_inline_uses < b->remaining_inline_uses);
}
struct component_census_list component_census_list_clone(struct component_census_list x) {
    struct component_census_list copy = COPY(x);
    EACH (item, copy) *item = component_census_clone(item);
    return copy;
}
bool component_census_list_equal(struct component_census_list a, struct component_census_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_census_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_census_list_compare(struct component_census_list a, struct component_census_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_census_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct framing_census framing_census_clone(const struct framing_census *x) {
    struct framing_census copy = *x;
    copy.components = component_census_list_clone(copy.components);
    copy.final_defs = slice_list_clone(copy.final_defs);
    return copy;
}
bool framing_census_equal(const struct framing_census *a, const struct framing_census *b) {
    return component_census_list_equal(a->components, b->components) && slice_list_equal(a->final_defs, b->final_defs) && a->total_compiled_uses == b->total_compiled_uses && a->remaining_inline_uses == b->remaining_inline_uses && a->plan_nodes == b->plan_nodes && a->used_entry_fallback == b->used_entry_fallback;
}
int framing_census_compare(const struct framing_census *a, const struct framing_census *b) {
    int order = component_census_list_compare(a->components, b->components);
    if (!order) order = slice_list_compare(a->final_defs, b->final_defs);
    if (!order) order = (a->total_compiled_uses > b->total_compiled_uses) - (a->total_compiled_uses < b->total_compiled_uses);
    if (!order) order = (a->remaining_inline_uses > b->remaining_inline_uses) - (a->remaining_inline_uses < b->remaining_inline_uses);
    if (!order) order = (a->plan_nodes > b->plan_nodes) - (a->plan_nodes < b->plan_nodes);
    return order ? order : (a->used_entry_fallback > b->used_entry_fallback) - (a->used_entry_fallback < b->used_entry_fallback);
}
struct drawings drawings_clone(const struct drawings *x) {
    struct drawings copy = *x;
    copy.chosen_by = slice_set_clone(copy.chosen_by);
    return copy;
}
bool drawings_equal(const struct drawings *a, const struct drawings *b) {
    return a->arms == b->arms && slice_set_equal(a->chosen_by, b->chosen_by);
}
int drawings_compare(const struct drawings *a, const struct drawings *b) {
    int order = (a->arms > b->arms) - (a->arms < b->arms);
    return order ? order : slice_set_compare(a->chosen_by, b->chosen_by);
}
struct shared_inputs shared_inputs_clone(const struct shared_inputs *x) {
    struct shared_inputs copy = *x;
    copy.styles = syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_clone(copy.styles);
    copy.tint_props = slice_set_clone(copy.tint_props);
    return copy;
}
bool shared_inputs_equal(const struct shared_inputs *a, const struct shared_inputs *b) {
    return syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_equal(a->styles, b->styles) && slice_set_equal(a->tint_props, b->tint_props) && a->hidden_prop == b->hidden_prop && a->number_within == b->number_within;
}
int shared_inputs_compare(const struct shared_inputs *a, const struct shared_inputs *b) {
    int order = syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_compare(a->styles, b->styles);
    if (!order) order = slice_set_compare(a->tint_props, b->tint_props);
    if (!order) order = (a->hidden_prop > b->hidden_prop) - (a->hidden_prop < b->hidden_prop);
    return order ? order : (a->number_within > b->number_within) - (a->number_within < b->number_within);
}
struct style_leaf style_leaf_clone(const struct style_leaf *x) {
    return *x;
}
bool style_leaf_equal(const struct style_leaf *a, const struct style_leaf *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STYLE_LEAF_NUMBER:
        return a->number == b->number;
    case STYLE_LEAF_STRING:
        return slice_equal(a->string, b->string);
    case STYLE_LEAF_BOOL:
        return a->bool_ == b->bool_;
    case STYLE_LEAF_IDENT:
        return slice_equal(a->ident, b->ident);
    default:
        return true;
    }
}
int style_leaf_compare(const struct style_leaf *a, const struct style_leaf *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STYLE_LEAF_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case STYLE_LEAF_STRING: {
        return slice_compare(a->string, b->string);
    }
    case STYLE_LEAF_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case STYLE_LEAF_IDENT: {
        return slice_compare(a->ident, b->ident);
    }
    default:
        return 0;
    }
}
struct style_check style_check_clone(const struct style_check *x) {
    struct style_check copy = *x;
    copy.rows = generated_style_id_list_clone(copy.rows);
    return copy;
}
bool style_check_equal(const struct style_check *a, const struct style_check *b) {
    return slice_equal(a->attr, b->attr) && a->written == b->written && generated_style_id_list_equal(a->rows, b->rows) && a->shorthand == b->shorthand && syntax_span_option_equal(a->site, b->site);
}
int style_check_compare(const struct style_check *a, const struct style_check *b) {
    int order = slice_compare(a->attr, b->attr);
    if (!order) order = (a->written > b->written) - (a->written < b->written);
    if (!order) order = generated_style_id_list_compare(a->rows, b->rows);
    if (!order) order = (a->shorthand > b->shorthand) - (a->shorthand < b->shorthand);
    return order ? order : syntax_span_option_compare(a->site, b->site);
}
struct used used_clone(const struct used *x) {
    struct used copy = *x;
    copy.own = slice_list_clone(copy.own);
    return copy;
}
bool used_equal(const struct used *a, const struct used *b) {
    return slice_equal(a->control, b->control) && syntax_span_equal(a->at, b->at) && syntax_span_option_equal(a->accent, b->accent) && slice_list_equal(a->own, b->own);
}
int used_compare(const struct used *a, const struct used *b) {
    int order = slice_compare(a->control, b->control);
    if (!order) order = syntax_span_compare(a->at, b->at);
    if (!order) order = syntax_span_option_compare(a->accent, b->accent);
    return order ? order : slice_list_compare(a->own, b->own);
}
struct control_roles_part_list control_roles_part_list_clone(struct control_roles_part_list x) {
    struct control_roles_part_list copy = COPY(x);
    EACH (item, copy) *item = control_roles_part_clone(item);
    return copy;
}
bool control_roles_part_list_equal(struct control_roles_part_list a, struct control_roles_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(control_roles_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int control_roles_part_list_compare(struct control_roles_part_list a, struct control_roles_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = control_roles_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct icons_target_ref_list icons_target_ref_list_clone(struct icons_target_ref_list x) {
    struct icons_target_ref_list copy = COPY(x);
    return copy;
}
bool icons_target_ref_list_equal(struct icons_target_ref_list a, struct icons_target_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && icons_target_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int icons_target_ref_list_compare(struct icons_target_ref_list a, struct icons_target_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : icons_target_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct control_roles_found control_roles_found_clone(const struct control_roles_found *x) {
    struct control_roles_found copy = *x;
    copy.parts = control_roles_part_list_clone(copy.parts);
    copy.targets = icons_target_ref_list_clone(copy.targets);
    return copy;
}
bool control_roles_found_equal(const struct control_roles_found *a, const struct control_roles_found *b) {
    return slice_equal(a->parameter, b->parameter) && syntax_span_equal(a->span, b->span) && a->line == b->line && control_roles_part_list_equal(a->parts, b->parts) && icons_target_ref_list_equal(a->targets, b->targets);
}
int control_roles_found_compare(const struct control_roles_found *a, const struct control_roles_found *b) {
    int order = slice_compare(a->parameter, b->parameter);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = control_roles_part_list_compare(a->parts, b->parts);
    return order ? order : icons_target_ref_list_compare(a->targets, b->targets);
}
struct control_roles_part control_roles_part_clone(const struct control_roles_part *x) {
    struct control_roles_part copy = *x;
    copy.hosts = slice_list_clone(copy.hosts);
    copy.controls = slice_list_clone(copy.controls);
    return copy;
}
bool control_roles_part_equal(const struct control_roles_part *a, const struct control_roles_part *b) {
    return slice_list_equal(a->hosts, b->hosts) && slice_list_equal(a->controls, b->controls) && slice_equal(a->why, b->why);
}
int control_roles_part_compare(const struct control_roles_part *a, const struct control_roles_part *b) {
    int order = slice_list_compare(a->hosts, b->hosts);
    if (!order) order = slice_list_compare(a->controls, b->controls);
    return order ? order : slice_compare(a->why, b->why);
}
struct lower_control_roles_rows lower_control_roles_rows_clone(const struct lower_control_roles_rows *x) {
    struct lower_control_roles_rows copy = *x;
    copy.own = ast_attr_list_clone(copy.own);
    copy.branches = ast_attr_ref_list_list_clone(copy.branches);
    return copy;
}
bool lower_control_roles_rows_equal(const struct lower_control_roles_rows *a, const struct lower_control_roles_rows *b) {
    return ast_attr_list_equal(a->own, b->own) && ast_attr_ref_list_list_equal(a->branches, b->branches);
}
int lower_control_roles_rows_compare(const struct lower_control_roles_rows *a, const struct lower_control_roles_rows *b) {
    int order = ast_attr_list_compare(a->own, b->own);
    return order ? order : ast_attr_ref_list_list_compare(a->branches, b->branches);
}
struct slice_declared_view_map slice_declared_view_map_clone(struct slice_declared_view_map x) {
    struct slice_declared_view_map copy = COPY(x);
    EACH (item, copy) {
        item->value = declared_view_clone(&item->value);
    }
    return copy;
}
bool slice_declared_view_map_equal(struct slice_declared_view_map a, struct slice_declared_view_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && declared_view_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_declared_view_map_compare(struct slice_declared_view_map a, struct slice_declared_view_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = declared_view_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stop_mode_option stop_mode_option_clone(struct stop_mode_option x) {
    return x;
}
bool stop_mode_option_equal(struct stop_mode_option a, struct stop_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stop_mode_option_compare(struct stop_mode_option a, struct stop_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct rows_said_list rows_said_list_clone(struct rows_said_list x) {
    struct rows_said_list copy = COPY(x);
    EACH (item, copy) *item = rows_said_clone(item);
    return copy;
}
bool rows_said_list_equal(struct rows_said_list a, struct rows_said_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rows_said_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int rows_said_list_compare(struct rows_said_list a, struct rows_said_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rows_said_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct left left_clone(const struct left *x) {
    struct left copy = *x;
    copy.words = slice_set_clone(copy.words);
    copy.roles = slice_set_clone(copy.roles);
    return copy;
}
bool left_equal(const struct left *a, const struct left *b) {
    return slice_set_equal(a->words, b->words) && slice_set_equal(a->roles, b->roles) && a->computed == b->computed;
}
int left_compare(const struct left *a, const struct left *b) {
    int order = slice_set_compare(a->words, b->words);
    if (!order) order = slice_set_compare(a->roles, b->roles);
    return order ? order : (a->computed > b->computed) - (a->computed < b->computed);
}
struct scan_read scan_read_clone(const struct scan_read *x) {
    struct scan_read copy = *x;
    copy.literals = slice_syntax_span_bool_triple_list_clone(copy.literals);
    copy.folded = slice_set_clone(copy.folded);
    copy.rows = rows_said_list_clone(copy.rows);
    copy.left = left_clone(&copy.left);
    return copy;
}
bool scan_read_equal(const struct scan_read *a, const struct scan_read *b) {
    return slice_syntax_span_bool_triple_list_equal(a->literals, b->literals) && a->computed == b->computed && a->computed_measure == b->computed_measure && slice_set_equal(a->folded, b->folded) && rows_said_list_equal(a->rows, b->rows) && left_equal(&a->left, &b->left);
}
int scan_read_compare(const struct scan_read *a, const struct scan_read *b) {
    int order = slice_syntax_span_bool_triple_list_compare(a->literals, b->literals);
    if (!order) order = (a->computed > b->computed) - (a->computed < b->computed);
    if (!order) order = (a->computed_measure > b->computed_measure) - (a->computed_measure < b->computed_measure);
    if (!order) order = slice_set_compare(a->folded, b->folded);
    if (!order) order = rows_said_list_compare(a->rows, b->rows);
    return order ? order : left_compare(&a->left, &b->left);
}
struct lower_rows_row_list lower_rows_row_list_clone(struct lower_rows_row_list x) {
    struct lower_rows_row_list copy = COPY(x);
    EACH (item, copy) *item = lower_rows_row_clone(item);
    return copy;
}
bool lower_rows_row_list_equal(struct lower_rows_row_list a, struct lower_rows_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_rows_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_rows_row_list_compare(struct lower_rows_row_list a, struct lower_rows_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_rows_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct design_scan design_scan_clone(const struct design_scan *x) {
    struct design_scan copy = *x;
    copy.declared = SHARE(copy.declared);
    copy.views = slice_declared_view_map_clone(copy.views);
    copy.carried_rows = ast_attr_list_clone(copy.carried_rows);
    copy.read = scan_read_clone(&copy.read);
    copy.rows = lower_rows_row_list_clone(copy.rows);
    return copy;
}
bool design_scan_equal(const struct design_scan *a, const struct design_scan *b) {
    return (a->declared == b->declared || (a->declared && b->declared && rows_declared_equal(a->declared, b->declared))) && slice_declared_view_map_equal(a->views, b->views) && ast_attr_list_equal(a->carried_rows, b->carried_rows) && scan_read_equal(&a->read, &b->read) && lower_rows_row_list_equal(a->rows, b->rows);
}
int design_scan_compare(const struct design_scan *a, const struct design_scan *b) {
    int order = (!a->declared || !b->declared ? !!a->declared - !!b->declared : rows_declared_compare(a->declared, b->declared));
    if (!order) order = slice_declared_view_map_compare(a->views, b->views);
    if (!order) order = ast_attr_list_compare(a->carried_rows, b->carried_rows);
    if (!order) order = scan_read_compare(&a->read, &b->read);
    return order ? order : lower_rows_row_list_compare(a->rows, b->rows);
}
struct design_scan_option design_scan_option_clone(struct design_scan_option x) {
    struct design_scan_option copy = x;
    if (copy.some) copy.value = design_scan_clone(&copy.value);
    return copy;
}
bool design_scan_option_equal(struct design_scan_option a, struct design_scan_option b) {
    return a.some == b.some && (!a.some || design_scan_equal(&a.value, &b.value));
}
int design_scan_option_compare(struct design_scan_option a, struct design_scan_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return design_scan_compare(&a.value, &b.value);
}
struct lower_options lower_options_clone(const struct lower_options *x) {
    struct lower_options copy = *x;
    copy.declared_views = slice_declared_view_map_clone(copy.declared_views);
    copy.offered_design_scan = design_scan_option_clone(copy.offered_design_scan);
    copy.in_canvas = slice_set_clone(copy.in_canvas);
    return copy;
}
bool lower_options_equal(const struct lower_options *a, const struct lower_options *b) {
    return slice_option_equal(a->shortcut_platform, b->shortcut_platform) && slice_option_equal(a->named_host, b->named_host) && a->hostless == b->hostless && a->android_target == b->android_target && a->ios_target == b->ios_target && a->web_target == b->web_target && a->reserve_literals == b->reserve_literals && slice_declared_view_map_equal(a->declared_views, b->declared_views) && stop_mode_option_equal(a->stop, b->stop) && a->keep_design_scan == b->keep_design_scan && design_scan_option_equal(a->offered_design_scan, b->offered_design_scan) && a->observe_icon_paths == b->observe_icon_paths && a->capture_framing_census == b->capture_framing_census && a->record_reads == b->record_reads && slice_set_equal(a->in_canvas, b->in_canvas);
}
int lower_options_compare(const struct lower_options *a, const struct lower_options *b) {
    int order = slice_option_compare(a->shortcut_platform, b->shortcut_platform);
    if (!order) order = slice_option_compare(a->named_host, b->named_host);
    if (!order) order = (a->hostless > b->hostless) - (a->hostless < b->hostless);
    if (!order) order = (a->android_target > b->android_target) - (a->android_target < b->android_target);
    if (!order) order = (a->ios_target > b->ios_target) - (a->ios_target < b->ios_target);
    if (!order) order = (a->web_target > b->web_target) - (a->web_target < b->web_target);
    if (!order) order = (a->reserve_literals > b->reserve_literals) - (a->reserve_literals < b->reserve_literals);
    if (!order) order = slice_declared_view_map_compare(a->declared_views, b->declared_views);
    if (!order) order = stop_mode_option_compare(a->stop, b->stop);
    if (!order) order = (a->keep_design_scan > b->keep_design_scan) - (a->keep_design_scan < b->keep_design_scan);
    if (!order) order = design_scan_option_compare(a->offered_design_scan, b->offered_design_scan);
    if (!order) order = (a->observe_icon_paths > b->observe_icon_paths) - (a->observe_icon_paths < b->observe_icon_paths);
    if (!order) order = (a->capture_framing_census > b->capture_framing_census) - (a->capture_framing_census < b->capture_framing_census);
    if (!order) order = (a->record_reads > b->record_reads) - (a->record_reads < b->record_reads);
    return order ? order : slice_set_compare(a->in_canvas, b->in_canvas);
}
struct framing_census_option framing_census_option_clone(struct framing_census_option x) {
    struct framing_census_option copy = x;
    if (copy.some) copy.value = framing_census_clone(&copy.value);
    return copy;
}
bool framing_census_option_equal(struct framing_census_option a, struct framing_census_option b) {
    return a.some == b.some && (!a.some || framing_census_equal(&a.value, &b.value));
}
int framing_census_option_compare(struct framing_census_option a, struct framing_census_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return framing_census_compare(&a.value, &b.value);
}
struct icons_target_list icons_target_list_clone(struct icons_target_list x) {
    struct icons_target_list copy = COPY(x);
    EACH (item, copy) *item = icons_target_clone(item);
    return copy;
}
bool icons_target_list_equal(struct icons_target_list a, struct icons_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(icons_target_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int icons_target_list_compare(struct icons_target_list a, struct icons_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = icons_target_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct asset_read_list asset_read_list_clone(struct asset_read_list x) {
    struct asset_read_list copy = COPY(x);
    return copy;
}
bool asset_read_list_equal(struct asset_read_list a, struct asset_read_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(asset_read_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int asset_read_list_compare(struct asset_read_list a, struct asset_read_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = asset_read_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_reads lower_reads_clone(const struct lower_reads *x) {
    struct lower_reads copy = *x;
    copy.targets = icons_target_list_clone(copy.targets);
    copy.assets = asset_read_list_clone(copy.assets);
    return copy;
}
bool lower_reads_equal(const struct lower_reads *a, const struct lower_reads *b) {
    return icons_target_list_equal(a->targets, b->targets) && asset_read_list_equal(a->assets, b->assets);
}
int lower_reads_compare(const struct lower_reads *a, const struct lower_reads *b) {
    int order = icons_target_list_compare(a->targets, b->targets);
    return order ? order : asset_read_list_compare(a->assets, b->assets);
}
struct lower_reads_option lower_reads_option_clone(struct lower_reads_option x) {
    struct lower_reads_option copy = x;
    if (copy.some) copy.value = lower_reads_clone(&copy.value);
    return copy;
}
bool lower_reads_option_equal(struct lower_reads_option a, struct lower_reads_option b) {
    return a.some == b.some && (!a.some || lower_reads_equal(&a.value, &b.value));
}
int lower_reads_option_compare(struct lower_reads_option a, struct lower_reads_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_reads_compare(&a.value, &b.value);
}
struct lower_capture lower_capture_clone(const struct lower_capture *x) {
    struct lower_capture copy = *x;
    copy.icon_paths = slice_list_clone(copy.icon_paths);
    copy.retention = retention_option_clone(copy.retention);
    copy.synthetic_candidates = slice_bool_pair_list_clone(copy.synthetic_candidates);
    copy.rows = lower_rows_row_list_clone(copy.rows);
    copy.left = left_clone(&copy.left);
    copy.design_scan = design_scan_option_clone(copy.design_scan);
    copy.framing_census = framing_census_option_clone(copy.framing_census);
    copy.reads = lower_reads_option_clone(copy.reads);
    copy.delays = task_list_clone(copy.delays);
    copy.unnamed_calls = syntax_span_syntax_span_list_map_clone(copy.unnamed_calls);
    return copy;
}
bool lower_capture_equal(const struct lower_capture *a, const struct lower_capture *b) {
    return slice_list_equal(a->icon_paths, b->icon_paths) && retention_option_equal(a->retention, b->retention) && slice_bool_pair_list_equal(a->synthetic_candidates, b->synthetic_candidates) && lower_rows_row_list_equal(a->rows, b->rows) && left_equal(&a->left, &b->left) && design_scan_option_equal(a->design_scan, b->design_scan) && framing_census_option_equal(a->framing_census, b->framing_census) && lower_reads_option_equal(a->reads, b->reads) && task_list_equal(a->delays, b->delays) && syntax_span_syntax_span_list_map_equal(a->unnamed_calls, b->unnamed_calls);
}
int lower_capture_compare(const struct lower_capture *a, const struct lower_capture *b) {
    int order = slice_list_compare(a->icon_paths, b->icon_paths);
    if (!order) order = retention_option_compare(a->retention, b->retention);
    if (!order) order = slice_bool_pair_list_compare(a->synthetic_candidates, b->synthetic_candidates);
    if (!order) order = lower_rows_row_list_compare(a->rows, b->rows);
    if (!order) order = left_compare(&a->left, &b->left);
    if (!order) order = design_scan_option_compare(a->design_scan, b->design_scan);
    if (!order) order = framing_census_option_compare(a->framing_census, b->framing_census);
    if (!order) order = lower_reads_option_compare(a->reads, b->reads);
    if (!order) order = task_list_compare(a->delays, b->delays);
    return order ? order : syntax_span_syntax_span_list_map_compare(a->unnamed_calls, b->unnamed_calls);
}
struct asset_read asset_read_clone(const struct asset_read *x) {
    return *x;
}
bool asset_read_equal(const struct asset_read *a, const struct asset_read *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ASSET_READ_SVG:
        return slice_equal(a->svg.first, b->svg.first) && u8_x32_option_equal(a->svg.second, b->svg.second);
    case ASSET_READ_PACKAGE_ICON:
        return slice_equal(a->package_icon.path, b->package_icon.path) && slice_equal(a->package_icon.root, b->package_icon.root) && u8_x32_equal(&a->package_icon.digest, &b->package_icon.digest);
    case ASSET_READ_LOCAL:
        return slice_equal(a->local.path, b->local.path) && slice_equal(a->local.resolved, b->local.resolved) && u8_x32_equal(&a->local.digest, &b->local.digest);
    default:
        return true;
    }
}
int asset_read_compare(const struct asset_read *a, const struct asset_read *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ASSET_READ_SVG: {
        int order = slice_compare(a->svg.first, b->svg.first);
        return order ? order : u8_x32_option_compare(a->svg.second, b->svg.second);
    }
    case ASSET_READ_PACKAGE_ICON: {
        int order = slice_compare(a->package_icon.path, b->package_icon.path);
        if (!order) order = slice_compare(a->package_icon.root, b->package_icon.root);
        return order ? order : u8_x32_compare(&a->package_icon.digest, &b->package_icon.digest);
    }
    case ASSET_READ_LOCAL: {
        int order = slice_compare(a->local.path, b->local.path);
        if (!order) order = slice_compare(a->local.resolved, b->local.resolved);
        return order ? order : u8_x32_compare(&a->local.digest, &b->local.digest);
    }
    default:
        return 0;
    }
}
struct style_validation_cache style_validation_cache_clone(const struct style_validation_cache *x) {
    struct style_validation_cache copy = *x;
    copy.probe = style_props_option_clone(copy.probe);
    copy.numbers = generated_style_id_u64_pair_set_clone(copy.numbers);
    copy.strings = generated_style_id_slice_set_map_clone(copy.strings);
    return copy;
}
bool style_validation_cache_equal(const struct style_validation_cache *a, const struct style_validation_cache *b) {
    return style_props_option_equal(a->probe, b->probe) && generated_style_id_u64_pair_set_equal(a->numbers, b->numbers) && generated_style_id_slice_set_map_equal(a->strings, b->strings);
}
int style_validation_cache_compare(const struct style_validation_cache *a, const struct style_validation_cache *b) {
    int order = style_props_option_compare(a->probe, b->probe);
    if (!order) order = generated_style_id_u64_pair_set_compare(a->numbers, b->numbers);
    return order ? order : generated_style_id_slice_set_map_compare(a->strings, b->strings);
}
struct icons_resolved_list icons_resolved_list_clone(struct icons_resolved_list x) {
    struct icons_resolved_list copy = COPY(x);
    return copy;
}
bool icons_resolved_list_equal(struct icons_resolved_list a, struct icons_resolved_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(icons_resolved_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int icons_resolved_list_compare(struct icons_resolved_list a, struct icons_resolved_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = icons_resolved_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct var_tokens_tokens var_tokens_tokens_clone(const struct var_tokens_tokens *x) {
    struct var_tokens_tokens copy = *x;
    copy.properties = slice_slice_syntax_span_pair_map_clone(copy.properties);
    copy.names = slice_measure_kind_option_pair_list_clone(copy.names);
    return copy;
}
bool var_tokens_tokens_equal(const struct var_tokens_tokens *a, const struct var_tokens_tokens *b) {
    return slice_slice_syntax_span_pair_map_equal(a->properties, b->properties) && slice_measure_kind_option_pair_list_equal(a->names, b->names) && a->designed == b->designed && a->parsed == b->parsed;
}
int var_tokens_tokens_compare(const struct var_tokens_tokens *a, const struct var_tokens_tokens *b) {
    int order = slice_slice_syntax_span_pair_map_compare(a->properties, b->properties);
    if (!order) order = slice_measure_kind_option_pair_list_compare(a->names, b->names);
    if (!order) order = (a->designed > b->designed) - (a->designed < b->designed);
    return order ? order : (a->parsed > b->parsed) - (a->parsed < b->parsed);
}
struct var_tokens_tokens_option var_tokens_tokens_option_clone(struct var_tokens_tokens_option x) {
    struct var_tokens_tokens_option copy = x;
    if (copy.some) copy.value = var_tokens_tokens_clone(&copy.value);
    return copy;
}
bool var_tokens_tokens_option_equal(struct var_tokens_tokens_option a, struct var_tokens_tokens_option b) {
    return a.some == b.some && (!a.some || var_tokens_tokens_equal(&a.value, &b.value));
}
int var_tokens_tokens_option_compare(struct var_tokens_tokens_option a, struct var_tokens_tokens_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return var_tokens_tokens_compare(&a.value, &b.value);
}
struct var_tokens_noted var_tokens_noted_clone(const struct var_tokens_noted *x) {
    struct var_tokens_noted copy = *x;
    copy.packages = design_source_list_clone(copy.packages);
    copy.theme = theme_decl_option_clone(copy.theme);
    copy.tokens = var_tokens_tokens_option_clone(copy.tokens);
    return copy;
}
bool var_tokens_noted_equal(const struct var_tokens_noted *a, const struct var_tokens_noted *b) {
    return slice_option_equal(a->design, b->design) && design_source_list_equal(a->packages, b->packages) && theme_decl_option_equal(a->theme, b->theme) && var_tokens_tokens_option_equal(a->tokens, b->tokens);
}
int var_tokens_noted_compare(const struct var_tokens_noted *a, const struct var_tokens_noted *b) {
    int order = slice_option_compare(a->design, b->design);
    if (!order) order = design_source_list_compare(a->packages, b->packages);
    if (!order) order = theme_decl_option_compare(a->theme, b->theme);
    return order ? order : var_tokens_tokens_option_compare(a->tokens, b->tokens);
}
struct var_tokens_noted_option var_tokens_noted_option_clone(struct var_tokens_noted_option x) {
    struct var_tokens_noted_option copy = x;
    if (copy.some) copy.value = var_tokens_noted_clone(&copy.value);
    return copy;
}
bool var_tokens_noted_option_equal(struct var_tokens_noted_option a, struct var_tokens_noted_option b) {
    return a.some == b.some && (!a.some || var_tokens_noted_equal(&a.value, &b.value));
}
int var_tokens_noted_option_compare(struct var_tokens_noted_option a, struct var_tokens_noted_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return var_tokens_noted_compare(&a.value, &b.value);
}
struct param_token_list param_token_list_clone(struct param_token_list x) {
    struct param_token_list copy = COPY(x);
    EACH (item, copy) *item = param_token_clone(item);
    return copy;
}
bool param_token_list_equal(struct param_token_list a, struct param_token_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(param_token_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int param_token_list_compare(struct param_token_list a, struct param_token_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = param_token_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_cx lower_cx_clone(const struct lower_cx *x) {
    struct lower_cx copy = *x;
    copy.titled_alerts = syntax_span_set_clone(copy.titled_alerts);
    copy.unnamed_calls = syntax_span_syntax_span_list_map_clone(copy.unnamed_calls);
    copy.style_cache = style_validation_cache_clone(&copy.style_cache);
    copy.icons = icons_resolved_list_clone(copy.icons);
    copy.icon_paths = slice_list_option_clone(copy.icon_paths);
    copy.reads = lower_reads_option_clone(copy.reads);
    copy.targets = icons_target_list_clone(copy.targets);
    copy.icons_used = slice_list_clone(copy.icons_used);
    copy.icons_refused = slice_list_clone(copy.icons_refused);
    copy.declared_views = slice_declared_view_map_clone(copy.declared_views);
    copy.scale_declared = slice_list_clone(copy.scale_declared);
    copy.package_sources = u32_list_clone(copy.package_sources);
    copy.var_design = var_tokens_noted_option_clone(copy.var_design);
    copy.roles = slice_syntax_span_pair_list_clone(copy.roles);
    copy.axes = slice_slice_list_pair_list_clone(copy.axes);
    copy.candidates = slice_bool_pair_list_clone(copy.candidates);
    copy.refused_colors = syntax_span_set_clone(copy.refused_colors);
    copy.measures = slice_measure_kind_slice_list_triple_list_clone(copy.measures);
    copy.retention = retention_option_clone(copy.retention);
    copy.motion = slice_slice_pair_list_clone(copy.motion);
    copy.params = param_token_list_clone(copy.params);
    copy.shown = param_token_list_clone(copy.shown);
    copy.design_scan = design_scan_option_clone(copy.design_scan);
    copy.rows = lower_rows_row_list_clone(copy.rows);
    copy.left = left_clone(&copy.left);
    copy.framing_census = framing_census_option_clone(copy.framing_census);
    copy.delays = task_list_clone(copy.delays);
    copy.apart = slice_set_clone(copy.apart);
    copy.in_canvas = slice_set_clone(copy.in_canvas);
    return copy;
}
bool lower_cx_equal(const struct lower_cx *a, const struct lower_cx *b) {
    return slice_option_equal(a->shortcut_platform, b->shortcut_platform) && slice_option_equal(a->named_host, b->named_host) && a->hostless == b->hostless && a->android_target == b->android_target && a->ios_target == b->ios_target && a->web_target == b->web_target && a->native_scene == b->native_scene && a->reserve_literals == b->reserve_literals && syntax_span_set_equal(a->titled_alerts, b->titled_alerts) && syntax_span_syntax_span_list_map_equal(a->unnamed_calls, b->unnamed_calls) && style_validation_cache_equal(&a->style_cache, &b->style_cache) && icons_resolved_list_equal(a->icons, b->icons) && slice_list_option_equal(a->icon_paths, b->icon_paths) && lower_reads_option_equal(a->reads, b->reads) && slice_option_equal(a->page_language, b->page_language) && icons_target_list_equal(a->targets, b->targets) && slice_list_equal(a->icons_used, b->icons_used) && a->icons_computed == b->icons_computed && a->icons_read == b->icons_read && slice_list_equal(a->icons_refused, b->icons_refused) && slice_declared_view_map_equal(a->declared_views, b->declared_views) && slice_list_equal(a->scale_declared, b->scale_declared) && u32_list_equal(a->package_sources, b->package_sources) && f64_bool_pair_option_equal(a->accent_ink, b->accent_ink) && f64_bool_pair_option_equal(a->accent_text, b->accent_text) && syntax_span_option_equal(a->accent_link, b->accent_link) && var_tokens_noted_option_equal(a->var_design, b->var_design) && slice_syntax_span_pair_list_equal(a->roles, b->roles) && slice_slice_list_pair_list_equal(a->axes, b->axes) && slice_bool_pair_list_equal(a->candidates, b->candidates) && syntax_span_set_equal(a->refused_colors, b->refused_colors) && slice_measure_kind_slice_list_triple_list_equal(a->measures, b->measures) && retention_option_equal(a->retention, b->retention) && slice_slice_pair_list_equal(a->motion, b->motion) && param_token_list_equal(a->params, b->params) && param_token_list_equal(a->shown, b->shown) && stop_mode_option_equal(a->stop, b->stop) && a->keep_design_scan == b->keep_design_scan && design_scan_option_equal(a->design_scan, b->design_scan) && lower_rows_row_list_equal(a->rows, b->rows) && left_equal(&a->left, &b->left) && a->capture_framing_census == b->capture_framing_census && framing_census_option_equal(a->framing_census, b->framing_census) && task_list_equal(a->delays, b->delays) && slice_set_equal(a->apart, b->apart) && slice_set_equal(a->in_canvas, b->in_canvas);
}
int lower_cx_compare(const struct lower_cx *a, const struct lower_cx *b) {
    int order = slice_option_compare(a->shortcut_platform, b->shortcut_platform);
    if (!order) order = slice_option_compare(a->named_host, b->named_host);
    if (!order) order = (a->hostless > b->hostless) - (a->hostless < b->hostless);
    if (!order) order = (a->android_target > b->android_target) - (a->android_target < b->android_target);
    if (!order) order = (a->ios_target > b->ios_target) - (a->ios_target < b->ios_target);
    if (!order) order = (a->web_target > b->web_target) - (a->web_target < b->web_target);
    if (!order) order = (a->native_scene > b->native_scene) - (a->native_scene < b->native_scene);
    if (!order) order = (a->reserve_literals > b->reserve_literals) - (a->reserve_literals < b->reserve_literals);
    if (!order) order = syntax_span_set_compare(a->titled_alerts, b->titled_alerts);
    if (!order) order = syntax_span_syntax_span_list_map_compare(a->unnamed_calls, b->unnamed_calls);
    if (!order) order = style_validation_cache_compare(&a->style_cache, &b->style_cache);
    if (!order) order = icons_resolved_list_compare(a->icons, b->icons);
    if (!order) order = slice_list_option_compare(a->icon_paths, b->icon_paths);
    if (!order) order = lower_reads_option_compare(a->reads, b->reads);
    if (!order) order = slice_option_compare(a->page_language, b->page_language);
    if (!order) order = icons_target_list_compare(a->targets, b->targets);
    if (!order) order = slice_list_compare(a->icons_used, b->icons_used);
    if (!order) order = (a->icons_computed > b->icons_computed) - (a->icons_computed < b->icons_computed);
    if (!order) order = (a->icons_read > b->icons_read) - (a->icons_read < b->icons_read);
    if (!order) order = slice_list_compare(a->icons_refused, b->icons_refused);
    if (!order) order = slice_declared_view_map_compare(a->declared_views, b->declared_views);
    if (!order) order = slice_list_compare(a->scale_declared, b->scale_declared);
    if (!order) order = u32_list_compare(a->package_sources, b->package_sources);
    if (!order) order = f64_bool_pair_option_compare(a->accent_ink, b->accent_ink);
    if (!order) order = f64_bool_pair_option_compare(a->accent_text, b->accent_text);
    if (!order) order = syntax_span_option_compare(a->accent_link, b->accent_link);
    if (!order) order = var_tokens_noted_option_compare(a->var_design, b->var_design);
    if (!order) order = slice_syntax_span_pair_list_compare(a->roles, b->roles);
    if (!order) order = slice_slice_list_pair_list_compare(a->axes, b->axes);
    if (!order) order = slice_bool_pair_list_compare(a->candidates, b->candidates);
    if (!order) order = syntax_span_set_compare(a->refused_colors, b->refused_colors);
    if (!order) order = slice_measure_kind_slice_list_triple_list_compare(a->measures, b->measures);
    if (!order) order = retention_option_compare(a->retention, b->retention);
    if (!order) order = slice_slice_pair_list_compare(a->motion, b->motion);
    if (!order) order = param_token_list_compare(a->params, b->params);
    if (!order) order = param_token_list_compare(a->shown, b->shown);
    if (!order) order = stop_mode_option_compare(a->stop, b->stop);
    if (!order) order = (a->keep_design_scan > b->keep_design_scan) - (a->keep_design_scan < b->keep_design_scan);
    if (!order) order = design_scan_option_compare(a->design_scan, b->design_scan);
    if (!order) order = lower_rows_row_list_compare(a->rows, b->rows);
    if (!order) order = left_compare(&a->left, &b->left);
    if (!order) order = (a->capture_framing_census > b->capture_framing_census) - (a->capture_framing_census < b->capture_framing_census);
    if (!order) order = framing_census_option_compare(a->framing_census, b->framing_census);
    if (!order) order = task_list_compare(a->delays, b->delays);
    if (!order) order = slice_set_compare(a->apart, b->apart);
    return order ? order : slice_set_compare(a->in_canvas, b->in_canvas);
}
struct edits_fix edits_fix_clone(const struct edits_fix *x) {
    return *x;
}
bool edits_fix_equal(const struct edits_fix *a, const struct edits_fix *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EDITS_FIX_BARE:
        return slice_equal(a->bare, b->bare);
    case EDITS_FIX_SPELLING:
        return slice_equal(a->spelling, b->spelling);
    default:
        return true;
    }
}
int edits_fix_compare(const struct edits_fix *a, const struct edits_fix *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EDITS_FIX_BARE: {
        return slice_compare(a->bare, b->bare);
    }
    case EDITS_FIX_SPELLING: {
        return slice_compare(a->spelling, b->spelling);
    }
    default:
        return 0;
    }
}
struct role_edit role_edit_clone(const struct role_edit *x) {
    return *x;
}
bool role_edit_equal(const struct role_edit *a, const struct role_edit *b) {
    return slice_equal(a->word, b->word) && size_range_equal(a->at, b->at) && edits_fix_equal(&a->fix, &b->fix);
}
int role_edit_compare(const struct role_edit *a, const struct role_edit *b) {
    int order = slice_compare(a->word, b->word);
    if (!order) order = size_range_compare(a->at, b->at);
    return order ? order : edits_fix_compare(&a->fix, &b->fix);
}
struct u32_surface_type_list_map u32_surface_type_list_map_clone(struct u32_surface_type_list_map x) {
    struct u32_surface_type_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = surface_type_list_clone(item->value);
    }
    return copy;
}
bool u32_surface_type_list_map_equal(struct u32_surface_type_list_map a, struct u32_surface_type_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && surface_type_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_surface_type_list_map_compare(struct u32_surface_type_list_map a, struct u32_surface_type_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = surface_type_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_surface_type_list_map_option u32_surface_type_list_map_option_clone(struct u32_surface_type_list_map_option x) {
    struct u32_surface_type_list_map_option copy = x;
    if (copy.some) copy.value = u32_surface_type_list_map_clone(copy.value);
    return copy;
}
bool u32_surface_type_list_map_option_equal(struct u32_surface_type_list_map_option a, struct u32_surface_type_list_map_option b) {
    return a.some == b.some && (!a.some || u32_surface_type_list_map_equal(a.value, b.value));
}
int u32_surface_type_list_map_option_compare(struct u32_surface_type_list_map_option a, struct u32_surface_type_list_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_surface_type_list_map_compare(a.value, b.value);
}
struct selection_list selection_list_clone(struct selection_list x) {
    struct selection_list copy = COPY(x);
    EACH (item, copy) *item = selection_clone(item);
    return copy;
}
bool selection_list_equal(struct selection_list a, struct selection_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(selection_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int selection_list_compare(struct selection_list a, struct selection_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = selection_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct selection_pending_list selection_pending_list_clone(struct selection_pending_list x) {
    struct selection_pending_list copy = COPY(x);
    EACH (item, copy) *item = selection_pending_clone(item);
    return copy;
}
bool selection_pending_list_equal(struct selection_pending_list a, struct selection_pending_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(selection_pending_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int selection_pending_list_compare(struct selection_pending_list a, struct selection_pending_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = selection_pending_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct attribute_arms_list attribute_arms_list_clone(struct attribute_arms_list x) {
    struct attribute_arms_list copy = COPY(x);
    return copy;
}
bool attribute_arms_list_equal(struct attribute_arms_list a, struct attribute_arms_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(attribute_arms_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int attribute_arms_list_compare(struct attribute_arms_list a, struct attribute_arms_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = attribute_arms_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_site_list node_site_list_clone(struct node_site_list x) {
    struct node_site_list copy = COPY(x);
    EACH (item, copy) *item = node_site_clone(item);
    return copy;
}
bool node_site_list_equal(struct node_site_list a, struct node_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_site_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_site_list_compare(struct node_site_list a, struct node_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_site_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sites_declared_list sites_declared_list_clone(struct sites_declared_list x) {
    struct sites_declared_list copy = COPY(x);
    return copy;
}
bool sites_declared_list_equal(struct sites_declared_list a, struct sites_declared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sites_declared_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sites_declared_list_compare(struct sites_declared_list a, struct sites_declared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sites_declared_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct binding_spans binding_spans_clone(const struct binding_spans *x) {
    struct binding_spans copy = *x;
    copy.props = u32_u16_pair_syntax_span_map_clone(copy.props);
    copy.events = u32_u32_pair_syntax_span_map_clone(copy.events);
    return copy;
}
bool binding_spans_equal(const struct binding_spans *a, const struct binding_spans *b) {
    return a->literal_props == b->literal_props && u32_u16_pair_syntax_span_map_equal(a->props, b->props) && u32_u32_pair_syntax_span_map_equal(a->events, b->events);
}
int binding_spans_compare(const struct binding_spans *a, const struct binding_spans *b) {
    int order = (a->literal_props > b->literal_props) - (a->literal_props < b->literal_props);
    if (!order) order = u32_u16_pair_syntax_span_map_compare(a->props, b->props);
    return order ? order : u32_u32_pair_syntax_span_map_compare(a->events, b->events);
}
struct binding_spans_option binding_spans_option_clone(struct binding_spans_option x) {
    struct binding_spans_option copy = x;
    if (copy.some) copy.value = binding_spans_clone(&copy.value);
    return copy;
}
bool binding_spans_option_equal(struct binding_spans_option a, struct binding_spans_option b) {
    return a.some == b.some && (!a.some || binding_spans_equal(&a.value, &b.value));
}
int binding_spans_option_compare(struct binding_spans_option a, struct binding_spans_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return binding_spans_compare(&a.value, &b.value);
}
struct slice_event_field_map slice_event_field_map_clone(struct slice_event_field_map x) {
    struct slice_event_field_map copy = COPY(x);
    EACH (item, copy) {
        item->value = event_field_clone(&item->value);
    }
    return copy;
}
bool slice_event_field_map_equal(struct slice_event_field_map a, struct slice_event_field_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && event_field_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_event_field_map_compare(struct slice_event_field_map a, struct slice_event_field_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = event_field_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct drag_path_list drag_path_list_clone(struct drag_path_list x) {
    struct drag_path_list copy = COPY(x);
    return copy;
}
bool drag_path_list_equal(struct drag_path_list a, struct drag_path_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(drag_path_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int drag_path_list_compare(struct drag_path_list a, struct drag_path_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = drag_path_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sites sites_clone(const struct sites *x) {
    struct sites copy = *x;
    copy.surface_signatures = u32_surface_type_list_map_option_clone(copy.surface_signatures);
    copy.selections = selection_list_clone(copy.selections);
    copy.selection_program = plan_option_clone(copy.selection_program);
    copy.unpruned = copy.unpruned ? BOX(plan_sites_pair_clone(copy.unpruned)) : nullptr;
    copy.pending = selection_pending_list_clone(copy.pending);
    copy.attribute_arms = attribute_arms_list_clone(copy.attribute_arms);
    copy.arm_program = u8_list_clone(copy.arm_program);
    copy.extents = syntax_span_syntax_span_map_clone(copy.extents);
    copy.instances = instance_list_clone(copy.instances);
    copy.component_uses = syntax_span_u32_pair_list_clone(copy.component_uses);
    copy.regions = u32_list_clone(copy.regions);
    copy.region_spans = syntax_span_syntax_span_pair_list_clone(copy.region_spans);
    copy.region_tags = u32_u32_map_clone(copy.region_tags);
    copy.nodes = node_site_list_clone(copy.nodes);
    copy.scroll_boxes = u32_list_clone(copy.scroll_boxes);
    copy.slots = sites_declared_list_clone(copy.slots);
    copy.derives = sites_declared_list_clone(copy.derives);
    copy.resources = sites_declared_list_clone(copy.resources);
    copy.actions = sites_declared_list_clone(copy.actions);
    copy.timers = syntax_span_list_clone(copy.timers);
    copy.sequences = syntax_span_list_clone(copy.sequences);
    copy.binding_spans = binding_spans_option_clone(copy.binding_spans);
    copy.tool_names = syntax_span_list_clone(copy.tool_names);
    copy.grid_reorder = syntax_span_set_clone(copy.grid_reorder);
    copy.event_fields = slice_event_field_map_clone(copy.event_fields);
    copy.expansions = u8_list_asm_expansion_list_map_clone(copy.expansions);
    copy.focus_stores = u32_set_clone(copy.focus_stores);
    copy.alert_checkboxes = syntax_span_set_clone(copy.alert_checkboxes);
    copy.list_looks = slice_syntax_span_map_clone(copy.list_looks);
    copy.share_files = u32_size_pair_syntax_span_syntax_span_list_pair_map_clone(copy.share_files);
    copy.drag_files = syntax_span_list_clone(copy.drag_files);
    copy.drag_paths = drag_path_list_clone(copy.drag_paths);
    copy.pressed_children = syntax_span_slice_pair_list_clone(copy.pressed_children);
    copy.svg_filters = slice_syntax_span_set_map_clone(copy.svg_filters);
    copy.button_subtitles = syntax_span_set_clone(copy.button_subtitles);
    copy.frame_sizing = syntax_span_set_clone(copy.frame_sizing);
    copy.translations = syntax_span_set_option_clone(copy.translations);
    copy.commands = u32_size_pair_syntax_span_map_option_clone(copy.commands);
    copy.writes = u64_syntax_span_pair_list_clone(copy.writes);
    return copy;
}
bool sites_equal(const struct sites *a, const struct sites *b) {
    return a->capture_omissions == b->capture_omissions && a->capture_uses == b->capture_uses && u32_surface_type_list_map_option_equal(a->surface_signatures, b->surface_signatures) && a->needs_signatures == b->needs_signatures && selection_list_equal(a->selections, b->selections) && plan_option_equal(a->selection_program, b->selection_program) && (a->unpruned == b->unpruned || (a->unpruned && b->unpruned && plan_sites_pair_equal(a->unpruned, b->unpruned))) && selection_pending_list_equal(a->pending, b->pending) && attribute_arms_list_equal(a->attribute_arms, b->attribute_arms) && u8_list_equal(a->arm_program, b->arm_program) && syntax_span_syntax_span_map_equal(a->extents, b->extents) && instance_list_equal(a->instances, b->instances) && syntax_span_u32_pair_list_equal(a->component_uses, b->component_uses) && u32_list_equal(a->regions, b->regions) && syntax_span_syntax_span_pair_list_equal(a->region_spans, b->region_spans) && u32_u32_map_equal(a->region_tags, b->region_tags) && node_site_list_equal(a->nodes, b->nodes) && u32_list_equal(a->scroll_boxes, b->scroll_boxes) && sites_declared_list_equal(a->slots, b->slots) && sites_declared_list_equal(a->derives, b->derives) && sites_declared_list_equal(a->resources, b->resources) && sites_declared_list_equal(a->actions, b->actions) && syntax_span_list_equal(a->timers, b->timers) && syntax_span_list_equal(a->sequences, b->sequences) && binding_spans_option_equal(a->binding_spans, b->binding_spans) && syntax_span_list_equal(a->tool_names, b->tool_names) && syntax_span_set_equal(a->grid_reorder, b->grid_reorder) && slice_event_field_map_equal(a->event_fields, b->event_fields) && u8_list_asm_expansion_list_map_equal(a->expansions, b->expansions) && u32_option_equal(a->current_action, b->current_action) && u32_set_equal(a->focus_stores, b->focus_stores) && a->reads_saved_focus == b->reads_saved_focus && syntax_span_set_equal(a->alert_checkboxes, b->alert_checkboxes) && syntax_span_option_equal(a->list_action, b->list_action) && syntax_span_option_equal(a->list_selection, b->list_selection) && slice_syntax_span_map_equal(a->list_looks, b->list_looks) && syntax_span_option_equal(a->dialog_bind, b->dialog_bind) && syntax_span_option_equal(a->split_read, b->split_read) && slice_syntax_span_pair_option_equal(a->pane_choice, b->pane_choice) && syntax_span_option_equal(a->form_width, b->form_width) && u32_size_pair_syntax_span_syntax_span_list_pair_map_equal(a->share_files, b->share_files) && syntax_span_list_equal(a->drag_files, b->drag_files) && drag_path_list_equal(a->drag_paths, b->drag_paths) && syntax_span_slice_pair_list_equal(a->pressed_children, b->pressed_children) && syntax_span_option_equal(a->atoms, b->atoms) && syntax_span_option_equal(a->undrawn_atoms, b->undrawn_atoms) && syntax_span_option_equal(a->apple_atoms, b->apple_atoms) && syntax_span_option_equal(a->input_decorations, b->input_decorations) && syntax_span_option_equal(a->backdrop, b->backdrop) && syntax_span_option_equal(a->section_reorder, b->section_reorder) && syntax_span_option_equal(a->textarea_dismissal, b->textarea_dismissal) && syntax_span_option_equal(a->default_focus, b->default_focus) && syntax_span_option_equal(a->speak_as, b->speak_as) && syntax_span_option_equal(a->access_details, b->access_details) && syntax_span_option_equal(a->slider_marks, b->slider_marks) && syntax_span_option_equal(a->text_suggestions, b->text_suggestions) && syntax_span_option_equal(a->activation_point, b->activation_point) && syntax_span_option_equal(a->input_labels, b->input_labels) && syntax_span_option_equal(a->button_value, b->button_value) && syntax_span_option_equal(a->neutral_value, b->neutral_value) && syntax_span_option_equal(a->stepper, b->stepper) && slice_syntax_span_set_map_equal(a->svg_filters, b->svg_filters) && syntax_span_option_equal(a->return_default, b->return_default) && syntax_span_option_equal(a->button_role, b->button_role) && syntax_span_option_equal(a->button_spinner, b->button_spinner) && syntax_span_option_equal(a->severity, b->severity) && syntax_span_option_equal(a->alert_icon, b->alert_icon) && syntax_span_option_equal(a->app_region, b->app_region) && syntax_span_set_equal(a->button_subtitles, b->button_subtitles) && syntax_span_option_equal(a->scale_pair, b->scale_pair) && syntax_span_slice_option_pair_option_equal(a->transform, b->transform) && syntax_span_option_equal(a->system_spacing, b->system_spacing) && syntax_span_option_equal(a->block_handles, b->block_handles) && syntax_span_option_equal(a->pan_start, b->pan_start) && syntax_span_option_equal(a->pan_switch, b->pan_switch) && syntax_span_set_equal(a->frame_sizing, b->frame_sizing) && syntax_span_option_equal(a->interest, b->interest) && syntax_span_option_equal(a->access_actions, b->access_actions) && syntax_span_option_equal(a->text_language, b->text_language) && syntax_span_option_equal(a->scroll_clip_margin, b->scroll_clip_margin) && syntax_span_option_equal(a->max_zoom, b->max_zoom) && syntax_span_set_option_equal(a->translations, b->translations) && u32_size_pair_syntax_span_map_option_equal(a->commands, b->commands) && u64_syntax_span_pair_list_equal(a->writes, b->writes);
}
int sites_compare(const struct sites *a, const struct sites *b) {
    int order = (a->capture_omissions > b->capture_omissions) - (a->capture_omissions < b->capture_omissions);
    if (!order) order = (a->capture_uses > b->capture_uses) - (a->capture_uses < b->capture_uses);
    if (!order) order = u32_surface_type_list_map_option_compare(a->surface_signatures, b->surface_signatures);
    if (!order) order = (a->needs_signatures > b->needs_signatures) - (a->needs_signatures < b->needs_signatures);
    if (!order) order = selection_list_compare(a->selections, b->selections);
    if (!order) order = plan_option_compare(a->selection_program, b->selection_program);
    if (!order) order = (!a->unpruned || !b->unpruned ? !!a->unpruned - !!b->unpruned : plan_sites_pair_compare(a->unpruned, b->unpruned));
    if (!order) order = selection_pending_list_compare(a->pending, b->pending);
    if (!order) order = attribute_arms_list_compare(a->attribute_arms, b->attribute_arms);
    if (!order) order = u8_list_compare(a->arm_program, b->arm_program);
    if (!order) order = syntax_span_syntax_span_map_compare(a->extents, b->extents);
    if (!order) order = instance_list_compare(a->instances, b->instances);
    if (!order) order = syntax_span_u32_pair_list_compare(a->component_uses, b->component_uses);
    if (!order) order = u32_list_compare(a->regions, b->regions);
    if (!order) order = syntax_span_syntax_span_pair_list_compare(a->region_spans, b->region_spans);
    if (!order) order = u32_u32_map_compare(a->region_tags, b->region_tags);
    if (!order) order = node_site_list_compare(a->nodes, b->nodes);
    if (!order) order = u32_list_compare(a->scroll_boxes, b->scroll_boxes);
    if (!order) order = sites_declared_list_compare(a->slots, b->slots);
    if (!order) order = sites_declared_list_compare(a->derives, b->derives);
    if (!order) order = sites_declared_list_compare(a->resources, b->resources);
    if (!order) order = sites_declared_list_compare(a->actions, b->actions);
    if (!order) order = syntax_span_list_compare(a->timers, b->timers);
    if (!order) order = syntax_span_list_compare(a->sequences, b->sequences);
    if (!order) order = binding_spans_option_compare(a->binding_spans, b->binding_spans);
    if (!order) order = syntax_span_list_compare(a->tool_names, b->tool_names);
    if (!order) order = syntax_span_set_compare(a->grid_reorder, b->grid_reorder);
    if (!order) order = slice_event_field_map_compare(a->event_fields, b->event_fields);
    if (!order) order = u8_list_asm_expansion_list_map_compare(a->expansions, b->expansions);
    if (!order) order = u32_option_compare(a->current_action, b->current_action);
    if (!order) order = u32_set_compare(a->focus_stores, b->focus_stores);
    if (!order) order = (a->reads_saved_focus > b->reads_saved_focus) - (a->reads_saved_focus < b->reads_saved_focus);
    if (!order) order = syntax_span_set_compare(a->alert_checkboxes, b->alert_checkboxes);
    if (!order) order = syntax_span_option_compare(a->list_action, b->list_action);
    if (!order) order = syntax_span_option_compare(a->list_selection, b->list_selection);
    if (!order) order = slice_syntax_span_map_compare(a->list_looks, b->list_looks);
    if (!order) order = syntax_span_option_compare(a->dialog_bind, b->dialog_bind);
    if (!order) order = syntax_span_option_compare(a->split_read, b->split_read);
    if (!order) order = slice_syntax_span_pair_option_compare(a->pane_choice, b->pane_choice);
    if (!order) order = syntax_span_option_compare(a->form_width, b->form_width);
    if (!order) order = u32_size_pair_syntax_span_syntax_span_list_pair_map_compare(a->share_files, b->share_files);
    if (!order) order = syntax_span_list_compare(a->drag_files, b->drag_files);
    if (!order) order = drag_path_list_compare(a->drag_paths, b->drag_paths);
    if (!order) order = syntax_span_slice_pair_list_compare(a->pressed_children, b->pressed_children);
    if (!order) order = syntax_span_option_compare(a->atoms, b->atoms);
    if (!order) order = syntax_span_option_compare(a->undrawn_atoms, b->undrawn_atoms);
    if (!order) order = syntax_span_option_compare(a->apple_atoms, b->apple_atoms);
    if (!order) order = syntax_span_option_compare(a->input_decorations, b->input_decorations);
    if (!order) order = syntax_span_option_compare(a->backdrop, b->backdrop);
    if (!order) order = syntax_span_option_compare(a->section_reorder, b->section_reorder);
    if (!order) order = syntax_span_option_compare(a->textarea_dismissal, b->textarea_dismissal);
    if (!order) order = syntax_span_option_compare(a->default_focus, b->default_focus);
    if (!order) order = syntax_span_option_compare(a->speak_as, b->speak_as);
    if (!order) order = syntax_span_option_compare(a->access_details, b->access_details);
    if (!order) order = syntax_span_option_compare(a->slider_marks, b->slider_marks);
    if (!order) order = syntax_span_option_compare(a->text_suggestions, b->text_suggestions);
    if (!order) order = syntax_span_option_compare(a->activation_point, b->activation_point);
    if (!order) order = syntax_span_option_compare(a->input_labels, b->input_labels);
    if (!order) order = syntax_span_option_compare(a->button_value, b->button_value);
    if (!order) order = syntax_span_option_compare(a->neutral_value, b->neutral_value);
    if (!order) order = syntax_span_option_compare(a->stepper, b->stepper);
    if (!order) order = slice_syntax_span_set_map_compare(a->svg_filters, b->svg_filters);
    if (!order) order = syntax_span_option_compare(a->return_default, b->return_default);
    if (!order) order = syntax_span_option_compare(a->button_role, b->button_role);
    if (!order) order = syntax_span_option_compare(a->button_spinner, b->button_spinner);
    if (!order) order = syntax_span_option_compare(a->severity, b->severity);
    if (!order) order = syntax_span_option_compare(a->alert_icon, b->alert_icon);
    if (!order) order = syntax_span_option_compare(a->app_region, b->app_region);
    if (!order) order = syntax_span_set_compare(a->button_subtitles, b->button_subtitles);
    if (!order) order = syntax_span_option_compare(a->scale_pair, b->scale_pair);
    if (!order) order = syntax_span_slice_option_pair_option_compare(a->transform, b->transform);
    if (!order) order = syntax_span_option_compare(a->system_spacing, b->system_spacing);
    if (!order) order = syntax_span_option_compare(a->block_handles, b->block_handles);
    if (!order) order = syntax_span_option_compare(a->pan_start, b->pan_start);
    if (!order) order = syntax_span_option_compare(a->pan_switch, b->pan_switch);
    if (!order) order = syntax_span_set_compare(a->frame_sizing, b->frame_sizing);
    if (!order) order = syntax_span_option_compare(a->interest, b->interest);
    if (!order) order = syntax_span_option_compare(a->access_actions, b->access_actions);
    if (!order) order = syntax_span_option_compare(a->text_language, b->text_language);
    if (!order) order = syntax_span_option_compare(a->scroll_clip_margin, b->scroll_clip_margin);
    if (!order) order = syntax_span_option_compare(a->max_zoom, b->max_zoom);
    if (!order) order = syntax_span_set_option_compare(a->translations, b->translations);
    if (!order) order = u32_size_pair_syntax_span_map_option_compare(a->commands, b->commands);
    return order ? order : u64_syntax_span_pair_list_compare(a->writes, b->writes);
}
struct sites_option sites_option_clone(struct sites_option x) {
    struct sites_option copy = x;
    if (copy.some) copy.value = sites_clone(&copy.value);
    return copy;
}
bool sites_option_equal(struct sites_option a, struct sites_option b) {
    return a.some == b.some && (!a.some || sites_equal(&a.value, &b.value));
}
int sites_option_compare(struct sites_option a, struct sites_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sites_compare(&a.value, &b.value);
}
struct plan_sites_option_pair plan_sites_option_pair_clone(const struct plan_sites_option_pair *x) {
    struct plan_sites_option_pair copy = *x;
    copy.first = plan_clone(&copy.first);
    copy.second = sites_option_clone(copy.second);
    return copy;
}
bool plan_sites_option_pair_equal(const struct plan_sites_option_pair *a, const struct plan_sites_option_pair *b) {
    return plan_equal(&a->first, &b->first) && sites_option_equal(a->second, b->second);
}
int plan_sites_option_pair_compare(const struct plan_sites_option_pair *a, const struct plan_sites_option_pair *b) {
    int order = plan_compare(&a->first, &b->first);
    return order ? order : sites_option_compare(a->second, b->second);
}
struct entry_lowered entry_lowered_clone(const struct entry_lowered *x) {
    struct entry_lowered copy = *x;
    copy.output = plan_sites_option_pair_clone(&copy.output);
    copy.pruned = copy.pruned ? BOX(pruned_clone(copy.pruned)) : nullptr;
    return copy;
}
bool entry_lowered_equal(const struct entry_lowered *a, const struct entry_lowered *b) {
    return plan_sites_option_pair_equal(&a->output, &b->output) && (a->pruned == b->pruned || (a->pruned && b->pruned && pruned_equal(a->pruned, b->pruned)));
}
int entry_lowered_compare(const struct entry_lowered *a, const struct entry_lowered *b) {
    int order = plan_sites_option_pair_compare(&a->output, &b->output);
    return order ? order : (!a->pruned || !b->pruned ? !!a->pruned - !!b->pruned : pruned_compare(a->pruned, b->pruned));
}
struct pruned pruned_clone(const struct pruned *x) {
    struct pruned copy = *x;
    copy.checked = types_checked_clone(&copy.checked);
    copy.options = lower_options_clone(&copy.options);
    return copy;
}
bool pruned_equal(const struct pruned *a, const struct pruned *b) {
    return types_checked_equal(&a->checked, &b->checked) && a->tier == b->tier && lower_options_equal(&a->options, &b->options);
}
int pruned_compare(const struct pruned *a, const struct pruned *b) {
    int order = types_checked_compare(&a->checked, &b->checked);
    if (!order) order = (a->tier > b->tier) - (a->tier < b->tier);
    return order ? order : lower_options_compare(&a->options, &b->options);
}
struct lowered_plan lowered_plan_clone(const struct lowered_plan *x) {
    struct lowered_plan copy = *x;
    switch (copy.kind) {
    case LOWERED_PLAN_ORDINARY:
        copy.ordinary = plan_clone(&copy.ordinary);
        break;
    case LOWERED_PLAN_COLLECTION:
        copy.collection.first = collection_plan_clone(&copy.collection.first);
        copy.collection.second = u8_list_clone(copy.collection.second);
        break;
    default:
        break;
    }
    return copy;
}
bool lowered_plan_equal(const struct lowered_plan *a, const struct lowered_plan *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LOWERED_PLAN_ORDINARY:
        return plan_equal(&a->ordinary, &b->ordinary);
    case LOWERED_PLAN_COLLECTION:
        return collection_plan_equal(&a->collection.first, &b->collection.first) && u8_list_equal(a->collection.second, b->collection.second);
    default:
        return true;
    }
}
int lowered_plan_compare(const struct lowered_plan *a, const struct lowered_plan *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LOWERED_PLAN_ORDINARY: {
        return plan_compare(&a->ordinary, &b->ordinary);
    }
    case LOWERED_PLAN_COLLECTION: {
        int order = collection_plan_compare(&a->collection.first, &b->collection.first);
        return order ? order : u8_list_compare(a->collection.second, b->collection.second);
    }
    default:
        return 0;
    }
}
struct lower_error lower_error_clone(const struct lower_error *x) {
    return *x;
}
bool lower_error_equal(const struct lower_error *a, const struct lower_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span);
}
int lower_error_compare(const struct lower_error *a, const struct lower_error *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct local_scope local_scope_clone(const struct local_scope *x) {
    return *x;
}
bool local_scope_equal(const struct local_scope *a, const struct local_scope *b) {
    return (a->scope == b->scope || (a->scope && b->scope && types_scope_equal(a->scope, b->scope))) && (a->locals == b->locals || (a->locals && b->locals && (*a->locals) == (*b->locals)));
}
int local_scope_compare(const struct local_scope *a, const struct local_scope *b) {
    int order = (!a->scope || !b->scope ? !!a->scope - !!b->scope : types_scope_compare(a->scope, b->scope));
    return order ? order : (!a->locals || !b->locals ? !!a->locals - !!b->locals : ((*a->locals) > (*b->locals)) - ((*a->locals) < (*b->locals)));
}
struct value_scope value_scope_clone(const struct value_scope *x) {
    return *x;
}
bool value_scope_equal(const struct value_scope *a, const struct value_scope *b) {
    return (a->first == b->first || (a->first && b->first && types_scope_equal(a->first, b->first))) && (a->second == b->second || (a->second && b->second && (*a->second) == (*b->second))) && a->third == b->third;
}
int value_scope_compare(const struct value_scope *a, const struct value_scope *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : types_scope_compare(a->first, b->first));
    if (!order) order = (!a->second || !b->second ? !!a->second - !!b->second : ((*a->second) > (*b->second)) - ((*a->second) < (*b->second)));
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct fn_budget fn_budget_clone(const struct fn_budget *x) {
    struct fn_budget copy = *x;
    copy.chain = slice_list_clone(copy.chain);
    copy.spent = slice_u32_u32_pair_map_clone(copy.spent);
    copy.shared = slice_u32_u32_pair_option_map_clone(copy.shared);
    copy.ternary_types = expr_ref_types_ty_option_map_clone(copy.ternary_types);
    return copy;
}
bool fn_budget_equal(const struct fn_budget *a, const struct fn_budget *b) {
    return slice_list_equal(a->chain, b->chain) && a->expansions == b->expansions && a->steps == b->steps && slice_u32_u32_pair_map_equal(a->spent, b->spent) && slice_u32_u32_pair_option_map_equal(a->shared, b->shared) && expr_ref_types_ty_option_map_equal(a->ternary_types, b->ternary_types);
}
int fn_budget_compare(const struct fn_budget *a, const struct fn_budget *b) {
    int order = slice_list_compare(a->chain, b->chain);
    if (!order) order = (a->expansions > b->expansions) - (a->expansions < b->expansions);
    if (!order) order = (a->steps > b->steps) - (a->steps < b->steps);
    if (!order) order = slice_u32_u32_pair_map_compare(a->spent, b->spent);
    if (!order) order = slice_u32_u32_pair_option_map_compare(a->shared, b->shared);
    return order ? order : expr_ref_types_ty_option_map_compare(a->ternary_types, b->ternary_types);
}
struct fetch fetch_clone(const struct fetch *x) {
    struct fetch copy = *x;
    copy.params = slice_list_clone(copy.params);
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    return copy;
}
bool fetch_equal(const struct fetch *a, const struct fetch *b) {
    return slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_equal(a->origin, b->origin) && slice_list_equal(a->params, b->params) && slice_slice_pair_list_equal(a->headers, b->headers) && slice_equal(a->body, b->body) && slice_equal(a->document, b->document) && slice_equal(a->pointer, b->pointer) && slice_option_equal(a->refusal, b->refusal) && syntax_span_option_equal(a->live, b->live) && u32_option_equal(a->timeout, b->timeout) && paging_option_equal(a->paging, b->paging) && slice_option_equal(a->secret, b->secret);
}
int fetch_compare(const struct fetch *a, const struct fetch *b) {
    int order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_compare(a->origin, b->origin);
    if (!order) order = slice_list_compare(a->params, b->params);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    if (!order) order = slice_compare(a->body, b->body);
    if (!order) order = slice_compare(a->document, b->document);
    if (!order) order = slice_compare(a->pointer, b->pointer);
    if (!order) order = slice_option_compare(a->refusal, b->refusal);
    if (!order) order = syntax_span_option_compare(a->live, b->live);
    if (!order) order = u32_option_compare(a->timeout, b->timeout);
    if (!order) order = paging_option_compare(a->paging, b->paging);
    return order ? order : slice_option_compare(a->secret, b->secret);
}
struct group group_clone(const struct group *x) {
    struct group copy = *x;
    copy.scope = types_scope_clone(&copy.scope);
    return copy;
}
bool group_equal(const struct group *a, const struct group *b) {
    return types_scope_equal(&a->scope, &b->scope) && size_option_equal(a->first, b->first);
}
int group_compare(const struct group *a, const struct group *b) {
    int order = types_scope_compare(&a->scope, &b->scope);
    return order ? order : size_option_compare(a->first, b->first);
}
struct axes axes_clone(struct axes x) {
    return x;
}
bool axes_equal(struct axes a, struct axes b) {
    return f32_x2_option_equal(a.wght, b.wght) && f32_x2_option_equal(a.wdth, b.wdth);
}
int axes_compare(struct axes a, struct axes b) {
    int order = f32_x2_option_compare(a.wght, b.wght);
    return order ? order : f32_x2_option_compare(a.wdth, b.wdth);
}
struct used_fields used_fields_clone(struct used_fields x) {
    return x;
}
bool used_fields_equal(struct used_fields a, struct used_fields b) {
    return a.narrow == b.narrow && a.styles == b.styles && a.ranges == b.ranges && a.file_sizes == b.file_sizes && a.durations == b.durations && a.relative_times == b.relative_times;
}
int used_fields_compare(struct used_fields a, struct used_fields b) {
    int order = (a.narrow > b.narrow) - (a.narrow < b.narrow);
    if (!order) order = (a.styles > b.styles) - (a.styles < b.styles);
    if (!order) order = (a.ranges > b.ranges) - (a.ranges < b.ranges);
    if (!order) order = (a.file_sizes > b.file_sizes) - (a.file_sizes < b.file_sizes);
    if (!order) order = (a.durations > b.durations) - (a.durations < b.durations);
    return order ? order : (a.relative_times > b.relative_times) - (a.relative_times < b.relative_times);
}
struct grouped_class_rows grouped_class_rows_clone(const struct grouped_class_rows *x) {
    return *x;
}
bool grouped_class_rows_equal(const struct grouped_class_rows *a, const struct grouped_class_rows *b) {
    return a->rows == b->rows && a->inspect == b->inspect && a->without_inherited == b->without_inherited && (a->cx == b->cx || (a->cx && b->cx && lower_cx_equal(a->cx, b->cx))) && a->follow == b->follow;
}
int grouped_class_rows_compare(const struct grouped_class_rows *a, const struct grouped_class_rows *b) {
    int order = 0;
    if (!order) order = (a->inspect > b->inspect) - (a->inspect < b->inspect);
    if (!order) order = 0;
    if (!order) order = (!a->cx || !b->cx ? !!a->cx - !!b->cx : lower_cx_compare(a->cx, b->cx));
    return order ? order : (a->follow > b->follow) - (a->follow < b->follow);
}
struct stray stray_clone(const struct stray *x) {
    return *x;
}
bool stray_equal(const struct stray *a, const struct stray *b) {
    return slice_equal(a->tag, b->tag) && syntax_span_equal(a->span, b->span) && slice_option_equal(a->flow, b->flow);
}
int stray_compare(const struct stray *a, const struct stray *b) {
    int order = slice_compare(a->tag, b->tag);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : slice_option_compare(a->flow, b->flow);
}
struct look look_clone(struct look x) {
    return x;
}
bool look_equal(struct look a, struct look b) {
    return slice_equal(a.style, b.style) && a.compact == b.compact && a.readable == b.readable;
}
int look_compare(struct look a, struct look b) {
    int order = slice_compare(a.style, b.style);
    if (!order) order = (a.compact > b.compact) - (a.compact < b.compact);
    return order ? order : (a.readable > b.readable) - (a.readable < b.readable);
}
struct inset_sheet inset_sheet_clone(const struct inset_sheet *x) {
    return *x;
}
bool inset_sheet_equal(const struct inset_sheet *a, const struct inset_sheet *b) {
    return look_equal(a->look, b->look) && f64_syntax_span_pair_option_equal(a->inset, b->inset) && a->windowed == b->windowed;
}
int inset_sheet_compare(const struct inset_sheet *a, const struct inset_sheet *b) {
    int order = look_compare(a->look, b->look);
    if (!order) order = f64_syntax_span_pair_option_compare(a->inset, b->inset);
    return order ? order : (a->windowed > b->windowed) - (a->windowed < b->windowed);
}
struct unfolded unfolded_clone(const struct unfolded *x) {
    struct unfolded copy = *x;
    switch (copy.kind) {
    case UNFOLDED_DIFFERS:
        copy.differs.first = ast_attr_clone(&copy.differs.first);
        break;
    default:
        break;
    }
    return copy;
}
bool unfolded_equal(const struct unfolded *a, const struct unfolded *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case UNFOLDED_DIFFERS:
        return ast_attr_equal(&a->differs.first, &b->differs.first) && a->differs.second == b->differs.second;
    default:
        return true;
    }
}
int unfolded_compare(const struct unfolded *a, const struct unfolded *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case UNFOLDED_DIFFERS: {
        int order = ast_attr_compare(&a->differs.first, &b->differs.first);
        return order ? order : (a->differs.second > b->differs.second) - (a->differs.second < b->differs.second);
    }
    default:
        return 0;
    }
}
struct inputs_field_option inputs_field_option_clone(struct inputs_field_option x) {
    return x;
}
bool inputs_field_option_equal(struct inputs_field_option a, struct inputs_field_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int inputs_field_option_compare(struct inputs_field_option a, struct inputs_field_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct part_place part_place_clone(const struct part_place *x) {
    struct part_place copy = *x;
    copy.row_attrs = ast_attr_list_clone(copy.row_attrs);
    return copy;
}
bool part_place_equal(const struct part_place *a, const struct part_place *b) {
    return a->i == b->i && a->last == b->last && a->stack == b->stack && ast_attr_list_equal(a->row_attrs, b->row_attrs) && grouped_class_rows_equal(&a->class, &b->class) && a->lines == b->lines && inputs_field_option_equal(a->field, b->field) && a->titled == b->titled && a->counted == b->counted && a->tint == b->tint && a->grow == b->grow;
}
int part_place_compare(const struct part_place *a, const struct part_place *b) {
    int order = (a->i > b->i) - (a->i < b->i);
    if (!order) order = (a->last > b->last) - (a->last < b->last);
    if (!order) order = (a->stack > b->stack) - (a->stack < b->stack);
    if (!order) order = ast_attr_list_compare(a->row_attrs, b->row_attrs);
    if (!order) order = grouped_class_rows_compare(&a->class, &b->class);
    if (!order) order = (a->lines > b->lines) - (a->lines < b->lines);
    if (!order) order = inputs_field_option_compare(a->field, b->field);
    if (!order) order = (a->titled > b->titled) - (a->titled < b->titled);
    if (!order) order = (a->counted > b->counted) - (a->counted < b->counted);
    if (!order) order = 0;
    return order ? order : 0;
}
struct count count_clone(const struct count *x) {
    struct count copy = *x;
    switch (copy.kind) {
    case COUNT_COND:
        copy.cond.first = expr_clone(&copy.cond.first);
        break;
    default:
        break;
    }
    return copy;
}
bool count_equal(const struct count *a, const struct count *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COUNT_KNOWN:
        return a->known == b->known;
    case COUNT_COND:
        return expr_equal(&a->cond.first, &b->cond.first) && a->cond.second == b->cond.second && a->cond.third == b->cond.third;
    default:
        return true;
    }
}
int count_compare(const struct count *a, const struct count *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COUNT_KNOWN: {
        return (a->known > b->known) - (a->known < b->known);
    }
    case COUNT_COND: {
        int order = expr_compare(&a->cond.first, &b->cond.first);
        if (!order) order = (a->cond.second > b->cond.second) - (a->cond.second < b->cond.second);
        return order ? order : (a->cond.third > b->cond.third) - (a->cond.third < b->cond.third);
    }
    default:
        return 0;
    }
}
struct svg svg_clone(const struct svg *x) {
    return *x;
}
bool svg_equal(const struct svg *a, const struct svg *b) {
    return slice_equal(a->view_box, b->view_box) && slice_equal(a->path, b->path) && a->even_odd == b->even_odd && slice_option_equal(a->not_template, b->not_template) && slice_equal(a->fix, b->fix);
}
int svg_compare(const struct svg *a, const struct svg *b) {
    int order = slice_compare(a->view_box, b->view_box);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = (a->even_odd > b->even_odd) - (a->even_odd < b->even_odd);
    if (!order) order = slice_option_compare(a->not_template, b->not_template);
    return order ? order : slice_compare(a->fix, b->fix);
}
struct icons_resolved icons_resolved_clone(const struct icons_resolved *x) {
    return *x;
}
bool icons_resolved_equal(const struct icons_resolved *a, const struct icons_resolved *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->sf, b->sf) && slice_equal(a->view_box, b->view_box) && slice_equal(a->path, b->path) && slice_equal(a->svg, b->svg);
}
int icons_resolved_compare(const struct icons_resolved *a, const struct icons_resolved *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->sf, b->sf);
    if (!order) order = slice_compare(a->view_box, b->view_box);
    if (!order) order = slice_compare(a->path, b->path);
    return order ? order : slice_compare(a->svg, b->svg);
}
struct home home_clone(const struct home *x) {
    return *x;
}
bool home_equal(const struct home *a, const struct home *b) {
    return slice_option_equal(a->root, b->root) && slice_option_equal(a->package, b->package);
}
int home_compare(const struct home *a, const struct home *b) {
    int order = slice_option_compare(a->root, b->root);
    return order ? order : slice_option_compare(a->package, b->package);
}
struct icons_target icons_target_clone(const struct icons_target *x) {
    struct icons_target copy = *x;
    copy.from = slice_list_clone(copy.from);
    return copy;
}
bool icons_target_equal(const struct icons_target *a, const struct icons_target *b) {
    return slice_equal(a->name, b->name) && slice_list_equal(a->from, b->from);
}
int icons_target_compare(const struct icons_target *a, const struct icons_target *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : slice_list_compare(a->from, b->from);
}
struct unread unread_clone(const struct unread *x) {
    return *x;
}
bool unread_equal(const struct unread *a, const struct unread *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case UNREAD_MISSING:
        return slice_equal(a->missing, b->missing);
    case UNREAD_FAILED:
        return slice_equal(a->failed, b->failed);
    default:
        return true;
    }
}
int unread_compare(const struct unread *a, const struct unread *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case UNREAD_MISSING: {
        return slice_compare(a->missing, b->missing);
    }
    case UNREAD_FAILED: {
        return slice_compare(a->failed, b->failed);
    }
    default:
        return 0;
    }
}
struct fold_string fold_string_clone(const struct fold_string *x) {
    struct fold_string copy = *x;
    switch (copy.kind) {
    case FOLD_STRING_LITERAL_TEMPLATE:
        copy.literal_template.first = template_part_list_clone(copy.literal_template.first);
        break;
    default:
        break;
    }
    return copy;
}
int fold_string_compare(const struct fold_string *a, const struct fold_string *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLD_STRING_BORROWED: {
        return slice_compare(a->borrowed, b->borrowed);
    }
    case FOLD_STRING_BUILT: {
        return slice_compare(a->built, b->built);
    }
    case FOLD_STRING_LITERAL_TEMPLATE: {
        int order = template_part_list_compare(a->literal_template.first, b->literal_template.first);
        return order ? order : (a->literal_template.second > b->literal_template.second) - (a->literal_template.second < b->literal_template.second);
    }
    default:
        return 0;
    }
}
struct keyframes_constant keyframes_constant_clone(const struct keyframes_constant *x) {
    struct keyframes_constant copy = *x;
    switch (copy.kind) {
    case KEYFRAMES_CONSTANT_STR:
        copy.str = fold_string_clone(&copy.str);
        break;
    default:
        break;
    }
    return copy;
}
bool keyframes_constant_equal(const struct keyframes_constant *a, const struct keyframes_constant *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case KEYFRAMES_CONSTANT_STR:
        return fold_string_equal(&a->str, &b->str);
    case KEYFRAMES_CONSTANT_NUMBER:
        return a->number == b->number;
    case KEYFRAMES_CONSTANT_BOOL:
        return a->bool_ == b->bool_;
    default:
        return true;
    }
}
int keyframes_constant_compare(const struct keyframes_constant *a, const struct keyframes_constant *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case KEYFRAMES_CONSTANT_STR: {
        return fold_string_compare(&a->str, &b->str);
    }
    case KEYFRAMES_CONSTANT_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case KEYFRAMES_CONSTANT_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    default:
        return 0;
    }
}
struct keyframes_limit_option keyframes_limit_option_clone(struct keyframes_limit_option x) {
    return x;
}
bool keyframes_limit_option_equal(struct keyframes_limit_option a, struct keyframes_limit_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int keyframes_limit_option_compare(struct keyframes_limit_option a, struct keyframes_limit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct keyframes_budget keyframes_budget_clone(const struct keyframes_budget *x) {
    return *x;
}
bool keyframes_budget_equal(const struct keyframes_budget *a, const struct keyframes_budget *b) {
    return a->steps == b->steps && keyframes_limit_option_equal(a->exhausted, b->exhausted);
}
int keyframes_budget_compare(const struct keyframes_budget *a, const struct keyframes_budget *b) {
    int order = (a->steps > b->steps) - (a->steps < b->steps);
    return order ? order : keyframes_limit_option_compare(a->exhausted, b->exhausted);
}
struct labelled_by_calls labelled_by_calls_clone(const struct labelled_by_calls *x) {
    struct labelled_by_calls copy = *x;
    copy.kept = slice_set_clone(copy.kept);
    copy.apart = slice_set_clone(copy.apart);
    return copy;
}
bool labelled_by_calls_equal(const struct labelled_by_calls *a, const struct labelled_by_calls *b) {
    return slice_set_equal(a->kept, b->kept) && (a->full == b->full || (a->full && b->full && expanded_equal(a->full, b->full))) && slice_set_equal(a->apart, b->apart) && a->missing == b->missing && a->unexpanded == b->unexpanded;
}
int labelled_by_calls_compare(const struct labelled_by_calls *a, const struct labelled_by_calls *b) {
    int order = slice_set_compare(a->kept, b->kept);
    if (!order) order = (!a->full || !b->full ? !!a->full - !!b->full : expanded_compare(a->full, b->full));
    if (!order) order = slice_set_compare(a->apart, b->apart);
    if (!order) order = (a->missing > b->missing) - (a->missing < b->missing);
    return order ? order : (a->unexpanded > b->unexpanded) - (a->unexpanded < b->unexpanded);
}
struct labelled_by_found labelled_by_found_clone(const struct labelled_by_found *x) {
    struct labelled_by_found copy = *x;
    copy.titles = slice_expr_slice_u32_bool_triple_list_pair_option_map_clone(copy.titles);
    copy.controls = ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_clone(copy.controls);
    return copy;
}
bool labelled_by_found_equal(const struct labelled_by_found *a, const struct labelled_by_found *b) {
    return slice_expr_slice_u32_bool_triple_list_pair_option_map_equal(a->titles, b->titles) && ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_equal(a->controls, b->controls);
}
int labelled_by_found_compare(const struct labelled_by_found *a, const struct labelled_by_found *b) {
    int order = slice_expr_slice_u32_bool_triple_list_pair_option_map_compare(a->titles, b->titles);
    return order ? order : ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list_compare(a->controls, b->controls);
}
struct authored authored_clone(const struct authored *x) {
    struct authored copy = *x;
    copy.attrs = syntax_span_authored_attribute_map_option_clone(copy.attrs);
    return copy;
}
bool authored_equal(const struct authored *a, const struct authored *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && syntax_span_authored_attribute_map_option_equal(a->attrs, b->attrs);
}
int authored_compare(const struct authored *a, const struct authored *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    return order ? order : syntax_span_authored_attribute_map_option_compare(a->attrs, b->attrs);
}
struct authored_option authored_option_clone(struct authored_option x) {
    struct authored_option copy = x;
    if (copy.some) copy.value = authored_clone(&copy.value);
    return copy;
}
bool authored_option_equal(struct authored_option a, struct authored_option b) {
    return a.some == b.some && (!a.some || authored_equal(&a.value, &b.value));
}
int authored_option_compare(struct authored_option a, struct authored_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return authored_compare(&a.value, &b.value);
}
struct theme_entry_list theme_entry_list_clone(struct theme_entry_list x) {
    struct theme_entry_list copy = COPY(x);
    EACH (item, copy) *item = theme_entry_clone(item);
    return copy;
}
bool theme_entry_list_equal(struct theme_entry_list a, struct theme_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(theme_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int theme_entry_list_compare(struct theme_entry_list a, struct theme_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = theme_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_scoped_property_map_list slice_scoped_property_map_list_clone(struct slice_scoped_property_map_list x) {
    struct slice_scoped_property_map_list copy = COPY(x);
    EACH (item, copy) *item = slice_scoped_property_map_clone((*item));
    return copy;
}
bool slice_scoped_property_map_list_equal(struct slice_scoped_property_map_list a, struct slice_scoped_property_map_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_scoped_property_map_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_scoped_property_map_list_compare(struct slice_scoped_property_map_list a, struct slice_scoped_property_map_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_scoped_property_map_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct properties properties_clone(const struct properties *x) {
    struct properties copy = *x;
    copy.declarations = slice_slice_syntax_span_pair_map_clone(copy.declarations);
    copy.references = slice_set_clone(copy.references);
    copy.design = slice_set_clone(copy.design);
    copy.used = slice_set_clone(copy.used);
    copy.stack = slice_scoped_property_map_list_clone(copy.stack);
    copy.settled = u32_list_clone(copy.settled);
    return copy;
}
bool properties_equal(const struct properties *a, const struct properties *b) {
    return slice_slice_syntax_span_pair_map_equal(a->declarations, b->declarations) && slice_set_equal(a->references, b->references) && slice_set_equal(a->design, b->design) && slice_set_equal(a->used, b->used) && slice_scoped_property_map_list_equal(a->stack, b->stack) && u32_list_equal(a->settled, b->settled);
}
int properties_compare(const struct properties *a, const struct properties *b) {
    int order = slice_slice_syntax_span_pair_map_compare(a->declarations, b->declarations);
    if (!order) order = slice_set_compare(a->references, b->references);
    if (!order) order = slice_set_compare(a->design, b->design);
    if (!order) order = slice_set_compare(a->used, b->used);
    if (!order) order = slice_scoped_property_map_list_compare(a->stack, b->stack);
    return order ? order : u32_list_compare(a->settled, b->settled);
}
struct svg_fold svg_fold_clone(const struct svg_fold *x) {
    return *x;
}
bool svg_fold_equal(const struct svg_fold *a, const struct svg_fold *b) {
    (void)a;
    (void)b;
    return true;
}
int svg_fold_compare(const struct svg_fold *a, const struct svg_fold *b) {
    (void)a;
    (void)b;
    return 0;
}
struct sharing sharing_clone(const struct sharing *x) {
    struct sharing copy = *x;
    copy.mutation_arms = u32_set_clone(copy.mutation_arms);
    copy.thunks = thunk_list_clone(copy.thunks);
    copy.by_inst_span = u32_syntax_span_pair_size_list_map_clone(copy.by_inst_span);
    copy.thunk_spans = syntax_span_set_clone(copy.thunk_spans);
    copy.rows = u32_types_ty_size_triple_option_list_clone(copy.rows);
    copy.active = size_set_clone(copy.active);
    copy.body_depths = size_list_clone(copy.body_depths);
    copy.properties = properties_clone(&copy.properties);
    copy.root_scope = types_scope_clone(&copy.root_scope);
    copy.instances = instance_list_clone(copy.instances);
    copy.regions = u32_u32_map_clone(copy.regions);
    copy.parents = u32_option_list_clone(copy.parents);
    copy.svg_arm_owners = u32_set_clone(copy.svg_arm_owners);
    return copy;
}
bool sharing_equal(const struct sharing *a, const struct sharing *b) {
    return u32_set_equal(a->mutation_arms, b->mutation_arms) && thunk_list_equal(a->thunks, b->thunks) && u32_syntax_span_pair_size_list_map_equal(a->by_inst_span, b->by_inst_span) && syntax_span_set_equal(a->thunk_spans, b->thunk_spans) && u32_types_ty_size_triple_option_list_equal(a->rows, b->rows) && size_set_equal(a->active, b->active) && size_list_equal(a->body_depths, b->body_depths) && properties_equal(&a->properties, &b->properties) && types_scope_equal(&a->root_scope, &b->root_scope) && u32_option_equal(a->arm, b->arm) && a->instance == b->instance && instance_list_equal(a->instances, b->instances) && u32_u32_map_equal(a->regions, b->regions) && u32_option_list_equal(a->parents, b->parents) && u32_set_equal(a->svg_arm_owners, b->svg_arm_owners) && svg_fold_equal(&a->svg_fold, &b->svg_fold);
}
int sharing_compare(const struct sharing *a, const struct sharing *b) {
    int order = u32_set_compare(a->mutation_arms, b->mutation_arms);
    if (!order) order = thunk_list_compare(a->thunks, b->thunks);
    if (!order) order = u32_syntax_span_pair_size_list_map_compare(a->by_inst_span, b->by_inst_span);
    if (!order) order = syntax_span_set_compare(a->thunk_spans, b->thunk_spans);
    if (!order) order = u32_types_ty_size_triple_option_list_compare(a->rows, b->rows);
    if (!order) order = size_set_compare(a->active, b->active);
    if (!order) order = size_list_compare(a->body_depths, b->body_depths);
    if (!order) order = properties_compare(&a->properties, &b->properties);
    if (!order) order = types_scope_compare(&a->root_scope, &b->root_scope);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    if (!order) order = instance_list_compare(a->instances, b->instances);
    if (!order) order = u32_u32_map_compare(a->regions, b->regions);
    if (!order) order = u32_option_list_compare(a->parents, b->parents);
    if (!order) order = u32_set_compare(a->svg_arm_owners, b->svg_arm_owners);
    return order ? order : svg_fold_compare(&a->svg_fold, &b->svg_fold);
}
struct visible_keys_reader_list visible_keys_reader_list_clone(struct visible_keys_reader_list x) {
    struct visible_keys_reader_list copy = COPY(x);
    return copy;
}
bool visible_keys_reader_list_equal(struct visible_keys_reader_list a, struct visible_keys_reader_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(visible_keys_reader_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int visible_keys_reader_list_compare(struct visible_keys_reader_list a, struct visible_keys_reader_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = visible_keys_reader_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_atoms_declared_map slice_atoms_declared_map_clone(struct slice_atoms_declared_map x) {
    struct slice_atoms_declared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = atoms_declared_clone(&item->value);
    }
    return copy;
}
bool slice_atoms_declared_map_equal(struct slice_atoms_declared_map a, struct slice_atoms_declared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && atoms_declared_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_atoms_declared_map_compare(struct slice_atoms_declared_map a, struct slice_atoms_declared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = atoms_declared_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_declared_font_map slice_declared_font_map_clone(struct slice_declared_font_map x) {
    struct slice_declared_font_map copy = COPY(x);
    EACH (item, copy) {
        item->value = declared_font_clone(&item->value);
    }
    return copy;
}
bool slice_declared_font_map_equal(struct slice_declared_font_map a, struct slice_declared_font_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && declared_font_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_declared_font_map_compare(struct slice_declared_font_map a, struct slice_declared_font_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = declared_font_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct control_part_list control_part_list_clone(struct control_part_list x) {
    struct control_part_list copy = COPY(x);
    return copy;
}
bool control_part_list_equal(struct control_part_list a, struct control_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(control_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int control_part_list_compare(struct control_part_list a, struct control_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = control_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_invocation_map u32_invocation_map_clone(struct u32_invocation_map x) {
    struct u32_invocation_map copy = COPY(x);
    return copy;
}
bool u32_invocation_map_equal(struct u32_invocation_map a, struct u32_invocation_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && invocation_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_invocation_map_compare(struct u32_invocation_map a, struct u32_invocation_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = invocation_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct list_actions list_actions_clone(const struct list_actions *x) {
    struct list_actions copy = *x;
    copy.row = u32_expr_pair_option_clone(copy.row);
    copy.actions = u32_invocation_map_clone(copy.actions);
    return copy;
}
bool list_actions_equal(const struct list_actions *a, const struct list_actions *b) {
    return u32_expr_pair_option_equal(a->row, b->row) && u32_invocation_map_equal(a->actions, b->actions);
}
int list_actions_compare(const struct list_actions *a, const struct list_actions *b) {
    int order = u32_expr_pair_option_compare(a->row, b->row);
    return order ? order : u32_invocation_map_compare(a->actions, b->actions);
}
struct parents parents_clone(struct parents x) {
    return x;
}
bool parents_equal(struct parents a, struct parents b) {
    return a.value == b.value;
}
int parents_compare(struct parents a, struct parents b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct menu_rows_parent_option menu_rows_parent_option_clone(struct menu_rows_parent_option x) {
    return x;
}
bool menu_rows_parent_option_equal(struct menu_rows_parent_option a, struct menu_rows_parent_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int menu_rows_parent_option_compare(struct menu_rows_parent_option a, struct menu_rows_parent_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct nav_place nav_place_clone(const struct nav_place *x) {
    struct nav_place copy = *x;
    switch (copy.kind) {
    case NAV_PLACE_ROOT_CHILD:
        copy.root_child.first = slice_list_clone(copy.root_child.first);
        copy.root_child.second = expr_list_clone(copy.root_child.second);
        break;
    case NAV_PLACE_TABBED_ROOT_CHILD:
        copy.tabbed_root_child.first = slice_list_clone(copy.tabbed_root_child.first);
        copy.tabbed_root_child.second = expr_list_clone(copy.tabbed_root_child.second);
        break;
    case NAV_PLACE_PANEL_CHILD:
        copy.panel_child.first = slice_list_clone(copy.panel_child.first);
        copy.panel_child.second = expr_list_clone(copy.panel_child.second);
        break;
    case NAV_PLACE_IN_ROOT:
        copy.in_root.first = slice_list_clone(copy.in_root.first);
        copy.in_root.second = expr_list_clone(copy.in_root.second);
        break;
    default:
        break;
    }
    return copy;
}
bool nav_place_equal(const struct nav_place *a, const struct nav_place *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case NAV_PLACE_ROOT_CHILD:
        return slice_list_equal(a->root_child.first, b->root_child.first) && expr_list_equal(a->root_child.second, b->root_child.second);
    case NAV_PLACE_TABBED_ROOT_CHILD:
        return slice_list_equal(a->tabbed_root_child.first, b->tabbed_root_child.first) && expr_list_equal(a->tabbed_root_child.second, b->tabbed_root_child.second);
    case NAV_PLACE_PANEL_CHILD:
        return slice_list_equal(a->panel_child.first, b->panel_child.first) && expr_list_equal(a->panel_child.second, b->panel_child.second);
    case NAV_PLACE_IN_ROOT:
        return slice_list_equal(a->in_root.first, b->in_root.first) && expr_list_equal(a->in_root.second, b->in_root.second);
    case NAV_PLACE_IN_ROUTE:
        return slice_option_equal(a->in_route.scroll, b->in_route.scroll) && a->in_route.bar_child == b->in_route.bar_child && a->in_route.cover_sides == b->in_route.cover_sides;
    default:
        return true;
    }
}
int nav_place_compare(const struct nav_place *a, const struct nav_place *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case NAV_PLACE_ROOT_CHILD: {
        int order = slice_list_compare(a->root_child.first, b->root_child.first);
        return order ? order : expr_list_compare(a->root_child.second, b->root_child.second);
    }
    case NAV_PLACE_TABBED_ROOT_CHILD: {
        int order = slice_list_compare(a->tabbed_root_child.first, b->tabbed_root_child.first);
        return order ? order : expr_list_compare(a->tabbed_root_child.second, b->tabbed_root_child.second);
    }
    case NAV_PLACE_PANEL_CHILD: {
        int order = slice_list_compare(a->panel_child.first, b->panel_child.first);
        return order ? order : expr_list_compare(a->panel_child.second, b->panel_child.second);
    }
    case NAV_PLACE_IN_ROOT: {
        int order = slice_list_compare(a->in_root.first, b->in_root.first);
        return order ? order : expr_list_compare(a->in_root.second, b->in_root.second);
    }
    case NAV_PLACE_IN_ROUTE: {
        int order = slice_option_compare(a->in_route.scroll, b->in_route.scroll);
        if (!order) order = (a->in_route.bar_child > b->in_route.bar_child) - (a->in_route.bar_child < b->in_route.bar_child);
        return order ? order : (a->in_route.cover_sides > b->in_route.cover_sides) - (a->in_route.cover_sides < b->in_route.cover_sides);
    }
    default:
        return 0;
    }
}
struct declared_routes_meta declared_routes_meta_clone(const struct declared_routes_meta *x) {
    struct declared_routes_meta copy = *x;
    copy.scrolls = slice_expr_pair_list_clone(copy.scrolls);
    return copy;
}
bool declared_routes_meta_equal(const struct declared_routes_meta *a, const struct declared_routes_meta *b) {
    return slice_equal(a->slot, b->slot) && slice_equal(a->back, b->back) && slice_expr_pair_list_equal(a->scrolls, b->scrolls);
}
int declared_routes_meta_compare(const struct declared_routes_meta *a, const struct declared_routes_meta *b) {
    int order = slice_compare(a->slot, b->slot);
    if (!order) order = slice_compare(a->back, b->back);
    return order ? order : slice_expr_pair_list_compare(a->scrolls, b->scrolls);
}
struct declared_routes_meta_option declared_routes_meta_option_clone(struct declared_routes_meta_option x) {
    struct declared_routes_meta_option copy = x;
    if (copy.some) copy.value = declared_routes_meta_clone(&copy.value);
    return copy;
}
bool declared_routes_meta_option_equal(struct declared_routes_meta_option a, struct declared_routes_meta_option b) {
    return a.some == b.some && (!a.some || declared_routes_meta_equal(&a.value, &b.value));
}
int declared_routes_meta_option_compare(struct declared_routes_meta_option a, struct declared_routes_meta_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return declared_routes_meta_compare(&a.value, &b.value);
}
struct naming_list naming_list_clone(struct naming_list x) {
    struct naming_list copy = COPY(x);
    EACH (item, copy) *item = naming_clone(item);
    return copy;
}
bool naming_list_equal(struct naming_list a, struct naming_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(naming_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int naming_list_compare(struct naming_list a, struct naming_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = naming_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct anchors anchors_clone(const struct anchors *x) {
    struct anchors copy = *x;
    copy.names = slice_set_clone(copy.names);
    copy.references = slice_syntax_span_pair_list_clone(copy.references);
    return copy;
}
bool anchors_equal(const struct anchors *a, const struct anchors *b) {
    return slice_set_equal(a->names, b->names) && slice_syntax_span_pair_list_equal(a->references, b->references);
}
int anchors_compare(const struct anchors *a, const struct anchors *b) {
    int order = slice_set_compare(a->names, b->names);
    return order ? order : slice_syntax_span_pair_list_compare(a->references, b->references);
}
struct hint_ids hint_ids_clone(const struct hint_ids *x) {
    struct hint_ids copy = *x;
    copy.declared = slice_bool_map_clone(copy.declared);
    copy.local = syntax_span_slice_bool_map_map_clone(copy.local);
    return copy;
}
bool hint_ids_equal(const struct hint_ids *a, const struct hint_ids *b) {
    return slice_bool_map_equal(a->declared, b->declared) && syntax_span_slice_bool_map_map_equal(a->local, b->local);
}
int hint_ids_compare(const struct hint_ids *a, const struct hint_ids *b) {
    int order = slice_bool_map_compare(a->declared, b->declared);
    return order ? order : syntax_span_slice_bool_map_map_compare(a->local, b->local);
}
struct lower_lowerer lower_lowerer_clone(const struct lower_lowerer *x) {
    struct lower_lowerer copy = *x;
    copy.authored_choices = authored_option_clone(copy.authored_choices);
    copy.b = plan_builder_clone(&copy.b);
    copy.window_margin_themes = style_style_theme_entry_list_list_option_clone(copy.window_margin_themes);
    copy.margin_values = syntax_span_syntax_span_slice_pair_map_clone(copy.margin_values);
    copy.field_defaults = slice_slice_pair_field_default_map_option_clone(copy.field_defaults);
    copy.theme = theme_entry_list_clone(copy.theme);
    copy.inherited_dials = slice_measure_kind_pair_list_clone(copy.inherited_dials);
    copy.sites = copy.sites ? BOX(sites_clone(copy.sites)) : nullptr;
    copy.sharing = sharing_clone(&copy.sharing);
    copy.reveal_view = ast_node_list_clone(copy.reveal_view);
    copy.visible_readers = visible_keys_reader_list_clone(copy.visible_readers);
    copy.canvas_targets = slice_set_clone(copy.canvas_targets);
    copy.ty_ids = slice_u32_map_clone(copy.ty_ids);
    copy.slots = u32_list_clone(copy.slots);
    copy.derives = u32_list_clone(copy.derives);
    copy.static_data_derives = slice_u32_map_clone(copy.static_data_derives);
    copy.resources = u32_list_clone(copy.resources);
    copy.mutations = u32_list_clone(copy.mutations);
    copy.mutation_slots = u32_list_clone(copy.mutation_slots);
    copy.slot_names = slice_size_size_result_map_clone(copy.slot_names);
    copy.action_names = slice_size_map_clone(copy.action_names);
    copy.mutation_names = slice_size_map_clone(copy.mutation_names);
    copy.source_params = slice_types_ty_list_map_clone(copy.source_params);
    copy.source_secrets = slice_slice_map_clone(copy.source_secrets);
    copy.actions = u32_list_clone(copy.actions);
    copy.styles = slice_ast_attr_list_map_clone(copy.styles);
    copy.omitted_styles = slice_ast_attr_list_map_clone(copy.omitted_styles);
    copy.decorations = slice_json_map_clone(copy.decorations);
    copy.decoration_scopes = u32_slice_slice_pair_list_map_clone(copy.decoration_scopes);
    copy.atoms = slice_atoms_declared_map_clone(copy.atoms);
    copy.atom_scopes = u32_slice_slice_pair_list_map_clone(copy.atom_scopes);
    copy.keyframes = slice_property_property_list_map_clone(copy.keyframes);
    copy.transform_keyframes = slice_set_clone(copy.transform_keyframes);
    copy.fns = slice_fn_decl_ref_expr_ref_pair_map_clone(copy.fns);
    copy.arm_scopes = u32_u8_pair_u32_types_scope_pair_map_clone(copy.arm_scopes);
    copy.declaration_arms = u32_u8_pair_set_clone(copy.declaration_arms);
    copy.carried_rows = ast_attr_list_clone(copy.carried_rows);
    copy.font_stacks = slice_u32_map_clone(copy.font_stacks);
    copy.declared_fonts = slice_declared_font_map_clone(copy.declared_fonts);
    copy.font_files = slice_slice_u64_i64_option_tuple_list_clone(copy.font_files);
    copy.fn_budget = fn_budget_clone(&copy.fn_budget);
    copy.fixed = bool_slice_pair_plan_code_map_clone(copy.fixed);
    copy.errors = lower_error_list_clone(copy.errors);
    copy.texts_used = slice_set_clone(copy.texts_used);
    copy.control_parts = control_part_list_clone(copy.control_parts);
    copy.library_buttons = lower_error_list_clone(copy.library_buttons);
    copy.part_names = syntax_span_slice_pair_list_clone(copy.part_names);
    copy.library_nodes = syntax_span_slice_pair_list_clone(copy.library_nodes);
    copy.list_actions = list_actions_clone(&copy.list_actions);
    copy.list_anchors = size_u32_pair_list_clone(copy.list_anchors);
    copy.site_slot_hosts = u32_list_clone(copy.site_slot_hosts);
    copy.sizing_titles = ast_attr_bool_pair_option_clone(copy.sizing_titles);
    copy.nav_place = nav_place_clone(&copy.nav_place);
    copy.declared_routes = declared_routes_meta_option_clone(copy.declared_routes);
    copy.naming = naming_list_clone(copy.naming);
    copy.fills = u32_u32_option_u32_option_pair_pair_list_clone(copy.fills);
    copy.anchors = anchors_clone(&copy.anchors);
    copy.hint_ids = hint_ids_clone(&copy.hint_ids);
    copy.host_transforms = syntax_span_u32_pair_set_clone(copy.host_transforms);
    copy.inherited_styles = ast_attr_list_list_clone(copy.inherited_styles);
    copy.components = compiled_clone(&copy.components);
    copy.cx = lower_cx_clone(&copy.cx);
    return copy;
}
bool lower_lowerer_equal(const struct lower_lowerer *a, const struct lower_lowerer *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && authored_option_equal(a->authored_choices, b->authored_choices) && plan_builder_equal(&a->b, &b->b) && style_style_theme_entry_list_list_option_equal(a->window_margin_themes, b->window_margin_themes) && syntax_span_syntax_span_slice_pair_map_equal(a->margin_values, b->margin_values) && slice_slice_pair_field_default_map_option_equal(a->field_defaults, b->field_defaults) && theme_entry_list_equal(a->theme, b->theme) && slice_measure_kind_pair_list_equal(a->inherited_dials, b->inherited_dials) && (a->sites == b->sites || (a->sites && b->sites && sites_equal(a->sites, b->sites))) && (a->origin == b->origin || (a->origin && b->origin && origin_state_equal(a->origin, b->origin))) && (a->text_styles == b->text_styles || (a->text_styles && b->text_styles && syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_equal((*a->text_styles), (*b->text_styles)))) && (a->types == b->types || (a->types && b->types && types_equal(a->types, b->types))) && sharing_equal(&a->sharing, &b->sharing) && (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && ast_node_list_equal(a->reveal_view, b->reveal_view) && visible_keys_reader_list_equal(a->visible_readers, b->visible_readers) && slice_set_equal(a->canvas_targets, b->canvas_targets) && slice_u32_map_equal(a->ty_ids, b->ty_ids) && u32_list_equal(a->slots, b->slots) && u32_list_equal(a->derives, b->derives) && slice_u32_map_equal(a->static_data_derives, b->static_data_derives) && a->in_early_root_slot_init == b->in_early_root_slot_init && u32_list_equal(a->resources, b->resources) && u32_list_equal(a->mutations, b->mutations) && u32_list_equal(a->mutation_slots, b->mutation_slots) && slice_size_size_result_map_equal(a->slot_names, b->slot_names) && slice_size_map_equal(a->action_names, b->action_names) && slice_size_map_equal(a->mutation_names, b->mutation_names) && slice_types_ty_list_map_equal(a->source_params, b->source_params) && slice_slice_map_equal(a->source_secrets, b->source_secrets) && u32_list_equal(a->actions, b->actions) && slice_ast_attr_list_map_equal(a->styles, b->styles) && slice_ast_attr_list_map_equal(a->omitted_styles, b->omitted_styles) && slice_json_map_equal(a->decorations, b->decorations) && u32_slice_slice_pair_list_map_equal(a->decoration_scopes, b->decoration_scopes) && slice_atoms_declared_map_equal(a->atoms, b->atoms) && u32_slice_slice_pair_list_map_equal(a->atom_scopes, b->atom_scopes) && slice_property_property_list_map_equal(a->keyframes, b->keyframes) && slice_set_equal(a->transform_keyframes, b->transform_keyframes) && slice_fn_decl_ref_expr_ref_pair_map_equal(a->fns, b->fns) && u32_u8_pair_u32_types_scope_pair_map_equal(a->arm_scopes, b->arm_scopes) && u32_u8_pair_set_equal(a->declaration_arms, b->declaration_arms) && ast_attr_list_equal(a->carried_rows, b->carried_rows) && slice_u32_map_equal(a->font_stacks, b->font_stacks) && slice_declared_font_map_equal(a->declared_fonts, b->declared_fonts) && slice_slice_u64_i64_option_tuple_list_equal(a->font_files, b->font_files) && fn_budget_equal(&a->fn_budget, &b->fn_budget) && bool_slice_pair_plan_code_map_equal(a->fixed, b->fixed) && lower_error_list_equal(a->errors, b->errors) && u32_option_equal(a->locale, b->locale) && a->sets_locale == b->sets_locale && u32_option_option_equal(a->format, b->format) && used_fields_equal(a->format_fields, b->format_fields) && slice_set_equal(a->texts_used, b->texts_used) && a->profile == b->profile && control_part_list_equal(a->control_parts, b->control_parts) && lower_error_list_equal(a->library_buttons, b->library_buttons) && syntax_span_slice_pair_list_equal(a->part_names, b->part_names) && syntax_span_slice_pair_list_equal(a->library_nodes, b->library_nodes) && a->svg_depth == b->svg_depth && a->in_dl_group == b->in_dl_group && a->in_header == b->in_header && a->in_bottom_toolbar == b->in_bottom_toolbar && a->element_children == b->element_children && a->row_depth == b->row_depth && list_actions_equal(&a->list_actions, &b->list_actions) && size_u32_pair_list_equal(a->list_anchors, b->list_anchors) && a->parent_positioned == b->parent_positioned && u32_option_equal(a->site_parent, b->site_parent) && u32_list_equal(a->site_slot_hosts, b->site_slot_hosts) && parents_equal(a->parents, b->parents) && bool_option_equal(a->parent_horizontal_flex, b->parent_horizontal_flex) && slice_option_equal(a->button_context, b->button_context) && ast_attr_bool_pair_option_equal(a->sizing_titles, b->sizing_titles) && menu_rows_parent_option_equal(a->menu_parent, b->menu_parent) && nav_place_equal(&a->nav_place, &b->nav_place) && declared_routes_meta_option_equal(a->declared_routes, b->declared_routes) && naming_list_equal(a->naming, b->naming) && u32_u32_option_u32_option_pair_pair_list_equal(a->fills, b->fills) && slice_option_equal(a->route_entry_var, b->route_entry_var) && slice_option_equal(a->route_arm_name, b->route_arm_name) && anchors_equal(&a->anchors, &b->anchors) && hint_ids_equal(&a->hint_ids, &b->hint_ids) && syntax_span_u32_pair_set_equal(a->host_transforms, b->host_transforms) && ast_attr_list_list_equal(a->inherited_styles, b->inherited_styles) && compiled_equal(&a->components, &b->components) && lower_cx_equal(&a->cx, &b->cx);
}
int lower_lowerer_compare(const struct lower_lowerer *a, const struct lower_lowerer *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = authored_option_compare(a->authored_choices, b->authored_choices);
    if (!order) order = plan_builder_compare(&a->b, &b->b);
    if (!order) order = style_style_theme_entry_list_list_option_compare(a->window_margin_themes, b->window_margin_themes);
    if (!order) order = syntax_span_syntax_span_slice_pair_map_compare(a->margin_values, b->margin_values);
    if (!order) order = slice_slice_pair_field_default_map_option_compare(a->field_defaults, b->field_defaults);
    if (!order) order = theme_entry_list_compare(a->theme, b->theme);
    if (!order) order = slice_measure_kind_pair_list_compare(a->inherited_dials, b->inherited_dials);
    if (!order) order = (!a->sites || !b->sites ? !!a->sites - !!b->sites : sites_compare(a->sites, b->sites));
    if (!order) order = (!a->origin || !b->origin ? !!a->origin - !!b->origin : origin_state_compare(a->origin, b->origin));
    if (!order) order = (!a->text_styles || !b->text_styles ? !!a->text_styles - !!b->text_styles : syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_compare((*a->text_styles), (*b->text_styles)));
    if (!order) order = (!a->types || !b->types ? !!a->types - !!b->types : types_compare(a->types, b->types));
    if (!order) order = sharing_compare(&a->sharing, &b->sharing);
    if (!order) order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = ast_node_list_compare(a->reveal_view, b->reveal_view);
    if (!order) order = visible_keys_reader_list_compare(a->visible_readers, b->visible_readers);
    if (!order) order = slice_set_compare(a->canvas_targets, b->canvas_targets);
    if (!order) order = slice_u32_map_compare(a->ty_ids, b->ty_ids);
    if (!order) order = u32_list_compare(a->slots, b->slots);
    if (!order) order = u32_list_compare(a->derives, b->derives);
    if (!order) order = slice_u32_map_compare(a->static_data_derives, b->static_data_derives);
    if (!order) order = (a->in_early_root_slot_init > b->in_early_root_slot_init) - (a->in_early_root_slot_init < b->in_early_root_slot_init);
    if (!order) order = u32_list_compare(a->resources, b->resources);
    if (!order) order = u32_list_compare(a->mutations, b->mutations);
    if (!order) order = u32_list_compare(a->mutation_slots, b->mutation_slots);
    if (!order) order = slice_size_size_result_map_compare(a->slot_names, b->slot_names);
    if (!order) order = slice_size_map_compare(a->action_names, b->action_names);
    if (!order) order = slice_size_map_compare(a->mutation_names, b->mutation_names);
    if (!order) order = slice_types_ty_list_map_compare(a->source_params, b->source_params);
    if (!order) order = slice_slice_map_compare(a->source_secrets, b->source_secrets);
    if (!order) order = u32_list_compare(a->actions, b->actions);
    if (!order) order = slice_ast_attr_list_map_compare(a->styles, b->styles);
    if (!order) order = slice_ast_attr_list_map_compare(a->omitted_styles, b->omitted_styles);
    if (!order) order = slice_json_map_compare(a->decorations, b->decorations);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->decoration_scopes, b->decoration_scopes);
    if (!order) order = slice_atoms_declared_map_compare(a->atoms, b->atoms);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->atom_scopes, b->atom_scopes);
    if (!order) order = slice_property_property_list_map_compare(a->keyframes, b->keyframes);
    if (!order) order = slice_set_compare(a->transform_keyframes, b->transform_keyframes);
    if (!order) order = slice_fn_decl_ref_expr_ref_pair_map_compare(a->fns, b->fns);
    if (!order) order = u32_u8_pair_u32_types_scope_pair_map_compare(a->arm_scopes, b->arm_scopes);
    if (!order) order = u32_u8_pair_set_compare(a->declaration_arms, b->declaration_arms);
    if (!order) order = ast_attr_list_compare(a->carried_rows, b->carried_rows);
    if (!order) order = slice_u32_map_compare(a->font_stacks, b->font_stacks);
    if (!order) order = slice_declared_font_map_compare(a->declared_fonts, b->declared_fonts);
    if (!order) order = slice_slice_u64_i64_option_tuple_list_compare(a->font_files, b->font_files);
    if (!order) order = fn_budget_compare(&a->fn_budget, &b->fn_budget);
    if (!order) order = bool_slice_pair_plan_code_map_compare(a->fixed, b->fixed);
    if (!order) order = lower_error_list_compare(a->errors, b->errors);
    if (!order) order = u32_option_compare(a->locale, b->locale);
    if (!order) order = (a->sets_locale > b->sets_locale) - (a->sets_locale < b->sets_locale);
    if (!order) order = u32_option_option_compare(a->format, b->format);
    if (!order) order = used_fields_compare(a->format_fields, b->format_fields);
    if (!order) order = slice_set_compare(a->texts_used, b->texts_used);
    if (!order) order = (a->profile > b->profile) - (a->profile < b->profile);
    if (!order) order = control_part_list_compare(a->control_parts, b->control_parts);
    if (!order) order = lower_error_list_compare(a->library_buttons, b->library_buttons);
    if (!order) order = syntax_span_slice_pair_list_compare(a->part_names, b->part_names);
    if (!order) order = syntax_span_slice_pair_list_compare(a->library_nodes, b->library_nodes);
    if (!order) order = (a->svg_depth > b->svg_depth) - (a->svg_depth < b->svg_depth);
    if (!order) order = (a->in_dl_group > b->in_dl_group) - (a->in_dl_group < b->in_dl_group);
    if (!order) order = (a->in_header > b->in_header) - (a->in_header < b->in_header);
    if (!order) order = (a->in_bottom_toolbar > b->in_bottom_toolbar) - (a->in_bottom_toolbar < b->in_bottom_toolbar);
    if (!order) order = (a->element_children > b->element_children) - (a->element_children < b->element_children);
    if (!order) order = (a->row_depth > b->row_depth) - (a->row_depth < b->row_depth);
    if (!order) order = list_actions_compare(&a->list_actions, &b->list_actions);
    if (!order) order = size_u32_pair_list_compare(a->list_anchors, b->list_anchors);
    if (!order) order = (a->parent_positioned > b->parent_positioned) - (a->parent_positioned < b->parent_positioned);
    if (!order) order = u32_option_compare(a->site_parent, b->site_parent);
    if (!order) order = u32_list_compare(a->site_slot_hosts, b->site_slot_hosts);
    if (!order) order = parents_compare(a->parents, b->parents);
    if (!order) order = bool_option_compare(a->parent_horizontal_flex, b->parent_horizontal_flex);
    if (!order) order = slice_option_compare(a->button_context, b->button_context);
    if (!order) order = ast_attr_bool_pair_option_compare(a->sizing_titles, b->sizing_titles);
    if (!order) order = menu_rows_parent_option_compare(a->menu_parent, b->menu_parent);
    if (!order) order = nav_place_compare(&a->nav_place, &b->nav_place);
    if (!order) order = declared_routes_meta_option_compare(a->declared_routes, b->declared_routes);
    if (!order) order = naming_list_compare(a->naming, b->naming);
    if (!order) order = u32_u32_option_u32_option_pair_pair_list_compare(a->fills, b->fills);
    if (!order) order = slice_option_compare(a->route_entry_var, b->route_entry_var);
    if (!order) order = slice_option_compare(a->route_arm_name, b->route_arm_name);
    if (!order) order = anchors_compare(&a->anchors, &b->anchors);
    if (!order) order = hint_ids_compare(&a->hint_ids, &b->hint_ids);
    if (!order) order = syntax_span_u32_pair_set_compare(a->host_transforms, b->host_transforms);
    if (!order) order = ast_attr_list_list_compare(a->inherited_styles, b->inherited_styles);
    if (!order) order = compiled_compare(&a->components, &b->components);
    return order ? order : lower_cx_compare(&a->cx, &b->cx);
}
struct inside inside_clone(const struct inside *x) {
    struct inside copy = *x;
    copy.sizing_titles = ast_attr_bool_pair_option_clone(copy.sizing_titles);
    copy.nav_place = nav_place_clone(&copy.nav_place);
    return copy;
}
bool inside_equal(const struct inside *a, const struct inside *b) {
    return a->svg_depth == b->svg_depth && a->positioned == b->positioned && slice_option_equal(a->button_context, b->button_context) && ast_attr_bool_pair_option_equal(a->sizing_titles, b->sizing_titles) && menu_rows_parent_option_equal(a->menu_parent, b->menu_parent) && parents_equal(a->parents, b->parents) && nav_place_equal(&a->nav_place, &b->nav_place) && bool_option_equal(a->horizontal_flex, b->horizontal_flex) && a->row_depth == b->row_depth && u32_option_equal(a->site_parent, b->site_parent) && a->in_dl_group == b->in_dl_group && a->in_header == b->in_header && a->in_bottom_toolbar == b->in_bottom_toolbar && slice_option_equal(a->route_entry_var, b->route_entry_var);
}
int inside_compare(const struct inside *a, const struct inside *b) {
    int order = (a->svg_depth > b->svg_depth) - (a->svg_depth < b->svg_depth);
    if (!order) order = (a->positioned > b->positioned) - (a->positioned < b->positioned);
    if (!order) order = slice_option_compare(a->button_context, b->button_context);
    if (!order) order = ast_attr_bool_pair_option_compare(a->sizing_titles, b->sizing_titles);
    if (!order) order = menu_rows_parent_option_compare(a->menu_parent, b->menu_parent);
    if (!order) order = parents_compare(a->parents, b->parents);
    if (!order) order = nav_place_compare(&a->nav_place, &b->nav_place);
    if (!order) order = bool_option_compare(a->horizontal_flex, b->horizontal_flex);
    if (!order) order = (a->row_depth > b->row_depth) - (a->row_depth < b->row_depth);
    if (!order) order = u32_option_compare(a->site_parent, b->site_parent);
    if (!order) order = (a->in_dl_group > b->in_dl_group) - (a->in_dl_group < b->in_dl_group);
    if (!order) order = (a->in_header > b->in_header) - (a->in_header < b->in_header);
    if (!order) order = (a->in_bottom_toolbar > b->in_bottom_toolbar) - (a->in_bottom_toolbar < b->in_bottom_toolbar);
    return order ? order : slice_option_compare(a->route_entry_var, b->route_entry_var);
}
struct declared_font declared_font_clone(const struct declared_font *x) {
    struct declared_font copy = *x;
    copy.faces = u16_bool_pair_list_clone(copy.faces);
    return copy;
}
bool declared_font_equal(const struct declared_font *a, const struct declared_font *b) {
    return a->stack == b->stack && u16_bool_pair_list_equal(a->faces, b->faces);
}
int declared_font_compare(const struct declared_font *a, const struct declared_font *b) {
    int order = (a->stack > b->stack) - (a->stack < b->stack);
    return order ? order : u16_bool_pair_list_compare(a->faces, b->faces);
}
struct font_use font_use_clone(const struct font_use *x) {
    struct font_use copy = *x;
    copy.font = declared_font_clone(&copy.font);
    return copy;
}
bool font_use_equal(const struct font_use *a, const struct font_use *b) {
    return declared_font_equal(&a->font, &b->font) && bool_option_equal(a->italic, b->italic);
}
int font_use_compare(const struct font_use *a, const struct font_use *b) {
    int order = declared_font_compare(&a->font, &b->font);
    return order ? order : bool_option_compare(a->italic, b->italic);
}
struct font_use_unit font_use_unit_clone(const struct font_use_unit *x) {
    return *x;
}
bool font_use_unit_equal(const struct font_use_unit *a, const struct font_use_unit *b) {
    return bool_option_equal(a->italic, b->italic);
}
int font_use_unit_compare(const struct font_use_unit *a, const struct font_use_unit *b) {
    return bool_option_compare(a->italic, b->italic);
}
struct substituted substituted_clone(const struct substituted *x) {
    struct substituted copy = *x;
    copy.values = slice_list_clone(copy.values);
    copy.derives = slice_expr_ref_pair_list_clone(copy.derives);
    copy.hidden = slice_list_clone(copy.hidden);
    copy.imported = slice_list_clone(copy.imported);
    return copy;
}
bool substituted_equal(const struct substituted *a, const struct substituted *b) {
    return slice_list_equal(a->values, b->values) && slice_expr_ref_pair_list_equal(a->derives, b->derives) && slice_list_equal(a->hidden, b->hidden) && slice_list_equal(a->imported, b->imported);
}
int substituted_compare(const struct substituted *a, const struct substituted *b) {
    int order = slice_list_compare(a->values, b->values);
    if (!order) order = slice_expr_ref_pair_list_compare(a->derives, b->derives);
    if (!order) order = slice_list_compare(a->hidden, b->hidden);
    return order ? order : slice_list_compare(a->imported, b->imported);
}
struct invocation invocation_clone(struct invocation x) {
    return x;
}
bool invocation_equal(struct invocation a, struct invocation b) {
    return a.target == b.target && a.ty == b.ty && u32_option_equal(a.mutation, b.mutation);
}
int invocation_compare(struct invocation a, struct invocation b) {
    int order = (a.target > b.target) - (a.target < b.target);
    if (!order) order = (a.ty > b.ty) - (a.ty < b.ty);
    return order ? order : u32_option_compare(a.mutation, b.mutation);
}
struct match_subject match_subject_clone(const struct match_subject *x) {
    struct match_subject copy = *x;
    switch (copy.kind) {
    case MATCH_SUBJECT_RESOURCE:
        copy.resource.ok_ty = types_ty_clone(&copy.resource.ok_ty);
        copy.resource.gate = expr_option_clone(copy.resource.gate);
        break;
    case MATCH_SUBJECT_MUTATION:
        copy.mutation.ok_ty = types_ty_clone(&copy.mutation.ok_ty);
        break;
    default:
        break;
    }
    return copy;
}
bool match_subject_equal(const struct match_subject *a, const struct match_subject *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MATCH_SUBJECT_RESOURCE:
        return a->resource.index == b->resource.index && types_ty_equal(&a->resource.ok_ty, &b->resource.ok_ty) && expr_option_equal(a->resource.gate, b->resource.gate);
    case MATCH_SUBJECT_MUTATION:
        return a->mutation.index == b->mutation.index && types_ty_equal(&a->mutation.ok_ty, &b->mutation.ok_ty);
    case MATCH_SUBJECT_TAGGED_ENUM:
        return slice_equal(a->tagged_enum.name, b->tagged_enum.name);
    default:
        return true;
    }
}
int match_subject_compare(const struct match_subject *a, const struct match_subject *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MATCH_SUBJECT_RESOURCE: {
        int order = (a->resource.index > b->resource.index) - (a->resource.index < b->resource.index);
        if (!order) order = types_ty_compare(&a->resource.ok_ty, &b->resource.ok_ty);
        return order ? order : expr_option_compare(a->resource.gate, b->resource.gate);
    }
    case MATCH_SUBJECT_MUTATION: {
        int order = (a->mutation.index > b->mutation.index) - (a->mutation.index < b->mutation.index);
        return order ? order : types_ty_compare(&a->mutation.ok_ty, &b->mutation.ok_ty);
    }
    case MATCH_SUBJECT_TAGGED_ENUM: {
        return slice_compare(a->tagged_enum.name, b->tagged_enum.name);
    }
    default:
        return 0;
    }
}
struct arm_binding_source arm_binding_source_clone(const struct arm_binding_source *x) {
    return *x;
}
bool arm_binding_source_equal(const struct arm_binding_source *a, const struct arm_binding_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ARM_BINDING_SOURCE_MUTATION_OK:
        return a->mutation_ok == b->mutation_ok;
    case ARM_BINDING_SOURCE_RESOURCE_FAILURE:
        return a->resource_failure == b->resource_failure;
    case ARM_BINDING_SOURCE_MUTATION_FAILURE:
        return a->mutation_failure == b->mutation_failure;
    case ARM_BINDING_SOURCE_ENUM_FIELD:
        return a->enum_field == b->enum_field;
    default:
        return true;
    }
}
int arm_binding_source_compare(const struct arm_binding_source *a, const struct arm_binding_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ARM_BINDING_SOURCE_MUTATION_OK: {
        return (a->mutation_ok > b->mutation_ok) - (a->mutation_ok < b->mutation_ok);
    }
    case ARM_BINDING_SOURCE_RESOURCE_FAILURE: {
        return (a->resource_failure > b->resource_failure) - (a->resource_failure < b->resource_failure);
    }
    case ARM_BINDING_SOURCE_MUTATION_FAILURE: {
        return (a->mutation_failure > b->mutation_failure) - (a->mutation_failure < b->mutation_failure);
    }
    case ARM_BINDING_SOURCE_ENUM_FIELD: {
        return (a->enum_field > b->enum_field) - (a->enum_field < b->enum_field);
    }
    default:
        return 0;
    }
}
struct media_literal media_literal_clone(struct media_literal x) {
    struct media_literal copy = x;
    switch (copy.kind) {
    case MEDIA_LITERAL_WORDS:
        copy.words = slice_list_clone(copy.words);
        break;
    default:
        break;
    }
    return copy;
}
bool media_literal_equal(struct media_literal a, struct media_literal b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MEDIA_LITERAL_WORDS:
        return slice_list_equal(a.words, b.words);
    default:
        return true;
    }
}
int media_literal_compare(struct media_literal a, struct media_literal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MEDIA_LITERAL_WORDS: {
        return slice_list_compare(a.words, b.words);
    }
    default:
        return 0;
    }
}
struct media_file media_file_clone(const struct media_file *x) {
    return *x;
}
bool media_file_equal(const struct media_file *a, const struct media_file *b) {
    return (a->node == b->node || (a->node && b->node && ast_node_equal(a->node, b->node))) && (a->address == b->address || (a->address && b->address && expr_equal(a->address, b->address))) && slice_equal(a->format, b->format) && syntax_span_option_equal(a->stacked, b->stacked);
}
int media_file_compare(const struct media_file *a, const struct media_file *b) {
    int order = (!a->node || !b->node ? !!a->node - !!b->node : ast_node_compare(a->node, b->node));
    if (!order) order = (!a->address || !b->address ? !!a->address - !!b->address : expr_compare(a->address, b->address));
    if (!order) order = slice_compare(a->format, b->format);
    return order ? order : syntax_span_option_compare(a->stacked, b->stacked);
}
struct lower_menus_row lower_menus_row_clone(const struct lower_menus_row *x) {
    struct lower_menus_row copy = *x;
    copy.positional = expr_list_clone(copy.positional);
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.arms = size_size_pair_list_clone(copy.arms);
    return copy;
}
bool lower_menus_row_equal(const struct lower_menus_row *a, const struct lower_menus_row *b) {
    return slice_equal(a->tag, b->tag) && expr_list_equal(a->positional, b->positional) && ast_attr_list_equal(a->attrs, b->attrs) && syntax_span_equal(a->span, b->span) && a->repeats == b->repeats && size_size_pair_list_equal(a->arms, b->arms);
}
int lower_menus_row_compare(const struct lower_menus_row *a, const struct lower_menus_row *b) {
    int order = slice_compare(a->tag, b->tag);
    if (!order) order = expr_list_compare(a->positional, b->positional);
    if (!order) order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->repeats > b->repeats) - (a->repeats < b->repeats);
    return order ? order : size_size_pair_list_compare(a->arms, b->arms);
}
struct motion_site motion_site_clone(const struct motion_site *x) {
    struct motion_site copy = *x;
    copy.tokens = slice_list_clone(copy.tokens);
    return copy;
}
bool motion_site_equal(const struct motion_site *a, const struct motion_site *b) {
    return syntax_span_equal(a->span, b->span) && slice_equal(a->attr, b->attr) && slice_option_equal(a->component, b->component) && slice_list_equal(a->tokens, b->tokens);
}
int motion_site_compare(const struct motion_site *a, const struct motion_site *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_compare(a->attr, b->attr);
    if (!order) order = slice_option_compare(a->component, b->component);
    return order ? order : slice_list_compare(a->tokens, b->tokens);
}
struct declared_view declared_view_clone(const struct declared_view *x) {
    struct declared_view copy = *x;
    copy.props = slice_slice_map_clone(copy.props);
    copy.required = slice_list_clone(copy.required);
    copy.events = SHARE(copy.events);
    return copy;
}
bool declared_view_equal(const struct declared_view *a, const struct declared_view *b) {
    return slice_equal(a->extension, b->extension) && slice_equal(a->package, b->package) && slice_slice_map_equal(a->props, b->props) && slice_list_equal(a->required, b->required) && json_equal(a->defaults, b->defaults) && (a->events == b->events || (a->events && b->events && slice_slice_list_map_equal((*a->events), (*b->events))));
}
int declared_view_compare(const struct declared_view *a, const struct declared_view *b) {
    int order = slice_compare(a->extension, b->extension);
    if (!order) order = slice_compare(a->package, b->package);
    if (!order) order = slice_slice_map_compare(a->props, b->props);
    if (!order) order = slice_list_compare(a->required, b->required);
    if (!order) order = json_compare(a->defaults, b->defaults);
    return order ? order : (!a->events || !b->events ? !!a->events - !!b->events : slice_slice_list_map_compare((*a->events), (*b->events)));
}
struct declared_view declared_view_default(void) {
    return (struct declared_view){.events = BOX((struct slice_slice_list_map){})};
}
struct element_step element_step_clone(const struct element_step *x) {
    struct element_step copy = *x;
    copy.group = copy.group ? BOX(group_clone(copy.group)) : nullptr;
    copy.children = ast_node_list_clone(copy.children);
    copy.nav_place = nav_place_clone(&copy.nav_place);
    return copy;
}
bool element_step_equal(const struct element_step *a, const struct element_step *b) {
    return a->id == b->id && (a->group == b->group || (a->group && b->group && group_equal(a->group, b->group))) && ast_node_list_equal(a->children, b->children) && slice_equal(a->tag, b->tag) && a->enters == b->enters && a->positioned == b->positioned && slice_option_equal(a->button_context, b->button_context) && menu_rows_parent_option_equal(a->menu_parent, b->menu_parent) && parents_equal(a->parents, b->parents) && bool_option_equal(a->horizontal_flex, b->horizontal_flex) && nav_place_equal(&a->nav_place, &b->nav_place) && a->rows == b->rows;
}
int element_step_compare(const struct element_step *a, const struct element_step *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = (!a->group || !b->group ? !!a->group - !!b->group : group_compare(a->group, b->group));
    if (!order) order = ast_node_list_compare(a->children, b->children);
    if (!order) order = slice_compare(a->tag, b->tag);
    if (!order) order = (a->enters > b->enters) - (a->enters < b->enters);
    if (!order) order = (a->positioned > b->positioned) - (a->positioned < b->positioned);
    if (!order) order = slice_option_compare(a->button_context, b->button_context);
    if (!order) order = menu_rows_parent_option_compare(a->menu_parent, b->menu_parent);
    if (!order) order = parents_compare(a->parents, b->parents);
    if (!order) order = bool_option_compare(a->horizontal_flex, b->horizontal_flex);
    if (!order) order = nav_place_compare(&a->nav_place, &b->nav_place);
    return order ? order : (a->rows > b->rows) - (a->rows < b->rows);
}
struct origin_state origin_state_clone(const struct origin_state *x) {
    struct origin_state copy = *x;
    copy.decl = collection_decl_clone(&copy.decl);
    copy.writes = syntax_span_collection_write_map_clone(copy.writes);
    copy.reads = syntax_span_set_clone(copy.reads);
    copy.outcomes = syntax_span_u32_u32_pair_map_clone(copy.outcomes);
    copy.entities = slice_list_clone(copy.entities);
    copy.drafts = u32_list_u32_map_clone(copy.drafts);
    copy.sites = write_site_list_clone(copy.sites);
    return copy;
}
bool origin_state_equal(const struct origin_state *a, const struct origin_state *b) {
    return collection_decl_equal(&a->decl, &b->decl) && paging_option_equal(a->paging, b->paging) && syntax_span_collection_write_map_equal(a->writes, b->writes) && syntax_span_set_equal(a->reads, b->reads) && syntax_span_u32_u32_pair_map_equal(a->outcomes, b->outcomes) && u32_u32_u32_triple_option_equal(a->statuses, b->statuses) && u32_u32_u32_option_triple_option_equal(a->types, b->types) && slice_list_equal(a->entities, b->entities) && u32_option_equal(a->region, b->region) && f64_option_equal(a->pitch, b->pitch) && u32_list_u32_map_equal(a->drafts, b->drafts) && write_site_list_equal(a->sites, b->sites) && a->action == b->action;
}
int origin_state_compare(const struct origin_state *a, const struct origin_state *b) {
    int order = collection_decl_compare(&a->decl, &b->decl);
    if (!order) order = paging_option_compare(a->paging, b->paging);
    if (!order) order = syntax_span_collection_write_map_compare(a->writes, b->writes);
    if (!order) order = syntax_span_set_compare(a->reads, b->reads);
    if (!order) order = syntax_span_u32_u32_pair_map_compare(a->outcomes, b->outcomes);
    if (!order) order = u32_u32_u32_triple_option_compare(a->statuses, b->statuses);
    if (!order) order = u32_u32_u32_option_triple_option_compare(a->types, b->types);
    if (!order) order = slice_list_compare(a->entities, b->entities);
    if (!order) order = u32_option_compare(a->region, b->region);
    if (!order) order = f64_option_compare(a->pitch, b->pitch);
    if (!order) order = u32_list_u32_map_compare(a->drafts, b->drafts);
    if (!order) order = write_site_list_compare(a->sites, b->sites);
    return order ? order : (a->action > b->action) - (a->action < b->action);
}
struct origin_origin origin_origin_clone(const struct origin_origin *x) {
    struct origin_origin copy = *x;
    copy.state = origin_state_clone(&copy.state);
    return copy;
}
bool origin_origin_equal(const struct origin_origin *a, const struct origin_origin *b) {
    return origin_state_equal(&a->state, &b->state) && a->finalize_account == b->finalize_account;
}
int origin_origin_compare(const struct origin_origin *a, const struct origin_origin *b) {
    int order = origin_state_compare(&a->state, &b->state);
    return order ? order : 0;
}
struct overflow_overflow overflow_overflow_clone(const struct overflow_overflow *x) {
    struct overflow_overflow copy = *x;
    copy.value = slice_option_slice_option_pair_list_clone(copy.value);
    return copy;
}
bool overflow_overflow_equal(const struct overflow_overflow *a, const struct overflow_overflow *b) {
    return slice_option_slice_option_pair_list_equal(a->value, b->value);
}
int overflow_overflow_compare(const struct overflow_overflow *a, const struct overflow_overflow *b) {
    return slice_option_slice_option_pair_list_compare(a->value, b->value);
}
struct param_token param_token_clone(const struct param_token *x) {
    struct param_token copy = *x;
    copy.param = component_param_clone(&copy.param);
    return copy;
}
bool param_token_equal(const struct param_token *a, const struct param_token *b) {
    return slice_equal(a->token, b->token) && slice_equal(a->full, b->full) && slice_equal(a->identity, b->identity) && component_param_equal(&a->param, &b->param) && slice_option_equal(a->package, b->package) && slice_option_equal(a->root, b->root);
}
int param_token_compare(const struct param_token *a, const struct param_token *b) {
    int order = slice_compare(a->token, b->token);
    if (!order) order = slice_compare(a->full, b->full);
    if (!order) order = slice_compare(a->identity, b->identity);
    if (!order) order = component_param_compare(&a->param, &b->param);
    if (!order) order = slice_option_compare(a->package, b->package);
    return order ? order : slice_option_compare(a->root, b->root);
}
struct params_shown params_shown_clone(const struct params_shown *x) {
    struct params_shown copy = *x;
    copy.names = slice_slice_map_clone(copy.names);
    copy.lengths = size_list_clone(copy.lengths);
    return copy;
}
bool params_shown_equal(const struct params_shown *a, const struct params_shown *b) {
    return slice_slice_map_equal(a->names, b->names) && size_list_equal(a->lengths, b->lengths);
}
int params_shown_compare(const struct params_shown *a, const struct params_shown *b) {
    int order = slice_slice_map_compare(a->names, b->names);
    return order ? order : size_list_compare(a->lengths, b->lengths);
}
struct params_folded params_folded_clone(const struct params_folded *x) {
    struct params_folded copy = *x;
    copy.tokens = slice_forma_check_checked_ref_map_clone(copy.tokens);
    copy.icons = slice_set_clone(copy.icons);
    return copy;
}
bool params_folded_equal(const struct params_folded *a, const struct params_folded *b) {
    return slice_forma_check_checked_ref_map_equal(a->tokens, b->tokens) && slice_set_equal(a->icons, b->icons);
}
int params_folded_compare(const struct params_folded *a, const struct params_folded *b) {
    int order = slice_forma_check_checked_ref_map_compare(a->tokens, b->tokens);
    return order ? order : slice_set_compare(a->icons, b->icons);
}
struct slice_param_token_ref_map slice_param_token_ref_map_clone(struct slice_param_token_ref_map x) {
    struct slice_param_token_ref_map copy = COPY(x);
    return copy;
}
bool slice_param_token_ref_map_equal(struct slice_param_token_ref_map a, struct slice_param_token_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && param_token_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_param_token_ref_map_compare(struct slice_param_token_ref_map a, struct slice_param_token_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : param_token_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct params_resolver params_resolver_clone(const struct params_resolver *x) {
    struct params_resolver copy = *x;
    copy.folds = forma_params_params_clone(&copy.folds);
    copy.index = params_index_clone(&copy.index);
    copy.by_token = slice_param_token_ref_map_clone(copy.by_token);
    return copy;
}
bool params_resolver_equal(const struct params_resolver *a, const struct params_resolver *b) {
    return forma_params_params_equal(&a->folds, &b->folds) && params_index_equal(&a->index, &b->index) && slice_param_token_ref_map_equal(a->by_token, b->by_token);
}
int params_resolver_compare(const struct params_resolver *a, const struct params_resolver *b) {
    int order = forma_params_params_compare(&a->folds, &b->folds);
    if (!order) order = params_index_compare(&a->index, &b->index);
    return order ? order : slice_param_token_ref_map_compare(a->by_token, b->by_token);
}
struct rewrite_at rewrite_at_clone(const struct rewrite_at *x) {
    return *x;
}
bool rewrite_at_equal(const struct rewrite_at *a, const struct rewrite_at *b) {
    return bool_bool_pair_equal(a->glued, b->glued) && scalar_option_equal(a->quote, b->quote) && syntax_span_equal(a->span, b->span) && a->value == b->value && a->quoted == b->quoted;
}
int rewrite_at_compare(const struct rewrite_at *a, const struct rewrite_at *b) {
    int order = bool_bool_pair_compare(a->glued, b->glued);
    if (!order) order = scalar_option_compare(a->quote, b->quote);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->value > b->value) - (a->value < b->value);
    return order ? order : (a->quoted > b->quoted) - (a->quoted < b->quoted);
}
struct owned owned_clone(const struct owned *x) {
    return *x;
}
bool owned_equal(const struct owned *a, const struct owned *b) {
    return syntax_span_equal(a->style, b->style) && slice_equal(a->name, b->name) && syntax_span_equal(a->owner, b->owner) && slice_equal(a->owner_name, b->owner_name);
}
int owned_compare(const struct owned *a, const struct owned *b) {
    int order = syntax_span_compare(a->style, b->style);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_compare(a->owner, b->owner);
    return order ? order : slice_compare(a->owner_name, b->owner_name);
}
struct plurals_test plurals_test_clone(const struct plurals_test *x) {
    struct plurals_test copy = *x;
    switch (copy.kind) {
    case PLURALS_TEST_OTHER:
        copy.other = slice_list_clone(copy.other);
        break;
    default:
        break;
    }
    return copy;
}
bool plurals_test_equal(const struct plurals_test *a, const struct plurals_test *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PLURALS_TEST_NUMBER:
        return a->number == b->number;
    case PLURALS_TEST_TEXT:
        return slice_equal(a->text, b->text);
    case PLURALS_TEST_CATEGORY:
        return slice_equal(a->category, b->category);
    case PLURALS_TEST_OTHER:
        return slice_list_equal(a->other, b->other);
    default:
        return true;
    }
}
int plurals_test_compare(const struct plurals_test *a, const struct plurals_test *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PLURALS_TEST_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case PLURALS_TEST_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case PLURALS_TEST_CATEGORY: {
        return slice_compare(a->category, b->category);
    }
    case PLURALS_TEST_OTHER: {
        return slice_list_compare(a->other, b->other);
    }
    default:
        return 0;
    }
}
struct plurals_test_slice_pair_list plurals_test_slice_pair_list_clone(struct plurals_test_slice_pair_list x) {
    struct plurals_test_slice_pair_list copy = COPY(x);
    EACH (item, copy) *item = plurals_test_slice_pair_clone(item);
    return copy;
}
bool plurals_test_slice_pair_list_equal(struct plurals_test_slice_pair_list a, struct plurals_test_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plurals_test_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plurals_test_slice_pair_list_compare(struct plurals_test_slice_pair_list a, struct plurals_test_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plurals_test_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct arms arms_clone(const struct arms *x) {
    struct arms copy = *x;
    copy.tests = plurals_test_slice_pair_list_clone(copy.tests);
    copy.texts = slice_slice_pair_list_clone(copy.texts);
    return copy;
}
bool arms_equal(const struct arms *a, const struct arms *b) {
    return plurals_test_slice_pair_list_equal(a->tests, b->tests) && slice_slice_pair_list_equal(a->texts, b->texts);
}
int arms_compare(const struct arms *a, const struct arms *b) {
    int order = plurals_test_slice_pair_list_compare(a->tests, b->tests);
    return order ? order : slice_slice_pair_list_compare(a->texts, b->texts);
}
struct plurals_selector plurals_selector_clone(const struct plurals_selector *x) {
    return *x;
}
bool plurals_selector_equal(const struct plurals_selector *a, const struct plurals_selector *b) {
    return a->value == b->value && u16_option_equal(a->size, b->size) && a->text == b->text;
}
int plurals_selector_compare(const struct plurals_selector *a, const struct plurals_selector *b) {
    int order = (a->value > b->value) - (a->value < b->value);
    if (!order) order = u16_option_compare(a->size, b->size);
    return order ? order : (a->text > b->text) - (a->text < b->text);
}
struct plurals_test_slice_pair_list_slice_list_pair_list plurals_test_slice_pair_list_slice_list_pair_list_clone(struct plurals_test_slice_pair_list_slice_list_pair_list x) {
    struct plurals_test_slice_pair_list_slice_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = plurals_test_slice_pair_list_slice_list_pair_clone(item);
    return copy;
}
bool plurals_test_slice_pair_list_slice_list_pair_list_equal(struct plurals_test_slice_pair_list_slice_list_pair_list a, struct plurals_test_slice_pair_list_slice_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plurals_test_slice_pair_list_slice_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plurals_test_slice_pair_list_slice_list_pair_list_compare(struct plurals_test_slice_pair_list_slice_list_pair_list a, struct plurals_test_slice_pair_list_slice_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plurals_test_slice_pair_list_slice_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plurals_choice plurals_choice_clone(const struct plurals_choice *x) {
    struct plurals_choice copy = *x;
    copy.groups = plurals_test_slice_pair_list_slice_list_pair_list_clone(copy.groups);
    return copy;
}
bool plurals_choice_equal(const struct plurals_choice *a, const struct plurals_choice *b) {
    return slice_equal(a->selector, b->selector) && a->plural == b->plural && plurals_test_slice_pair_list_slice_list_pair_list_equal(a->groups, b->groups);
}
int plurals_choice_compare(const struct plurals_choice *a, const struct plurals_choice *b) {
    int order = slice_compare(a->selector, b->selector);
    if (!order) order = (a->plural > b->plural) - (a->plural < b->plural);
    return order ? order : plurals_test_slice_pair_list_slice_list_pair_list_compare(a->groups, b->groups);
}
struct launch_walk launch_walk_clone(const struct launch_walk *x) {
    struct launch_walk copy = *x;
    copy.slots = u32_list_clone(copy.slots);
    copy.fns = slice_fn_decl_ref_expr_ref_pair_map_clone(copy.fns);
    copy.seen = bool_list_clone(copy.seen);
    copy.bound = slice_list_clone(copy.bound);
    return copy;
}
bool launch_walk_equal(const struct launch_walk *a, const struct launch_walk *b) {
    return (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && (a->scope == b->scope || (a->scope && b->scope && types_scope_equal(a->scope, b->scope))) && u32_option_equal(a->router, b->router) && u32_list_equal(a->slots, b->slots) && slice_fn_decl_ref_expr_ref_pair_map_equal(a->fns, b->fns) && (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && bool_list_equal(a->seen, b->seen) && slice_list_equal(a->bound, b->bound) && a->fn_depth == b->fn_depth && a->allow_account_resource == b->allow_account_resource;
}
int launch_walk_compare(const struct launch_walk *a, const struct launch_walk *b) {
    int order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = (!a->scope || !b->scope ? !!a->scope - !!b->scope : types_scope_compare(a->scope, b->scope));
    if (!order) order = u32_option_compare(a->router, b->router);
    if (!order) order = u32_list_compare(a->slots, b->slots);
    if (!order) order = slice_fn_decl_ref_expr_ref_pair_map_compare(a->fns, b->fns);
    if (!order) order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = bool_list_compare(a->seen, b->seen);
    if (!order) order = slice_list_compare(a->bound, b->bound);
    if (!order) order = (a->fn_depth > b->fn_depth) - (a->fn_depth < b->fn_depth);
    return order ? order : (a->allow_account_resource > b->allow_account_resource) - (a->allow_account_resource < b->allow_account_resource);
}
struct selection_input selection_input_clone(const struct selection_input *x) {
    struct selection_input copy = *x;
    copy.condition = expr_clone(&copy.condition);
    return copy;
}
bool selection_input_equal(const struct selection_input *a, const struct selection_input *b) {
    return slice_option_equal(a->name, b->name) && expr_equal(&a->condition, &b->condition) && syntax_span_syntax_span_pair_option_equal(a->class, b->class);
}
int selection_input_compare(const struct selection_input *a, const struct selection_input *b) {
    int order = slice_option_compare(a->name, b->name);
    if (!order) order = expr_compare(&a->condition, &b->condition);
    return order ? order : syntax_span_syntax_span_pair_option_compare(a->class, b->class);
}
struct selection_input_list selection_input_list_clone(struct selection_input_list x) {
    struct selection_input_list copy = COPY(x);
    EACH (item, copy) *item = selection_input_clone(item);
    return copy;
}
bool selection_input_list_equal(struct selection_input_list a, struct selection_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(selection_input_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int selection_input_list_compare(struct selection_input_list a, struct selection_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = selection_input_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct selection_choice selection_choice_clone(const struct selection_choice *x) {
    struct selection_choice copy = *x;
    copy.candidates = syntax_span_list_clone(copy.candidates);
    copy.value = expr_clone(&copy.value);
    copy.inputs = selection_input_list_clone(copy.inputs);
    return copy;
}
bool selection_choice_equal(const struct selection_choice *a, const struct selection_choice *b) {
    return syntax_span_list_equal(a->candidates, b->candidates) && expr_equal(&a->value, &b->value) && selection_input_list_equal(a->inputs, b->inputs);
}
int selection_choice_compare(const struct selection_choice *a, const struct selection_choice *b) {
    int order = syntax_span_list_compare(a->candidates, b->candidates);
    if (!order) order = expr_compare(&a->value, &b->value);
    return order ? order : selection_input_list_compare(a->inputs, b->inputs);
}
struct selection_pending selection_pending_clone(const struct selection_pending *x) {
    struct selection_pending copy = *x;
    copy.choice = selection_choice_clone(&copy.choice);
    copy.scope = types_scope_clone(&copy.scope);
    return copy;
}
bool selection_pending_equal(const struct selection_pending *a, const struct selection_pending *b) {
    return a->key == b->key && selection_choice_equal(&a->choice, &b->choice) && types_scope_equal(&a->scope, &b->scope) && a->locals == b->locals && u32_option_equal(a->def, b->def);
}
int selection_pending_compare(const struct selection_pending *a, const struct selection_pending *b) {
    int order = (a->key > b->key) - (a->key < b->key);
    if (!order) order = selection_choice_compare(&a->choice, &b->choice);
    if (!order) order = types_scope_compare(&a->scope, &b->scope);
    if (!order) order = (a->locals > b->locals) - (a->locals < b->locals);
    return order ? order : u32_option_compare(a->def, b->def);
}
struct selection selection_clone(const struct selection *x) {
    struct selection copy = *x;
    copy.candidates = syntax_span_list_clone(copy.candidates);
    copy.guards = plan_code_list_clone(copy.guards);
    copy.inputs = slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_clone(copy.inputs);
    return copy;
}
bool selection_equal(const struct selection *a, const struct selection *b) {
    return a->key == b->key && syntax_span_list_equal(a->candidates, b->candidates) && plan_code_equal(a->winner, b->winner) && plan_code_list_equal(a->guards, b->guards) && slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_equal(a->inputs, b->inputs);
}
int selection_compare(const struct selection *a, const struct selection *b) {
    int order = (a->key > b->key) - (a->key < b->key);
    if (!order) order = syntax_span_list_compare(a->candidates, b->candidates);
    if (!order) order = plan_code_compare(a->winner, b->winner);
    if (!order) order = plan_code_list_compare(a->guards, b->guards);
    return order ? order : slice_option_syntax_span_syntax_span_pair_plan_code_triple_list_compare(a->inputs, b->inputs);
}
struct attribute_arms attribute_arms_clone(const struct attribute_arms *x) {
    return *x;
}
bool attribute_arms_equal(const struct attribute_arms *a, const struct attribute_arms *b) {
    return a->key == b->key && slice_equal(a->attribute, b->attribute) && plan_code_equal(a->winner, b->winner) && syntax_span_x2_x2_equal(&a->leaves, &b->leaves) && syntax_span_x2_equal(&a->condition, &b->condition);
}
int attribute_arms_compare(const struct attribute_arms *a, const struct attribute_arms *b) {
    int order = (a->key > b->key) - (a->key < b->key);
    if (!order) order = slice_compare(a->attribute, b->attribute);
    if (!order) order = plan_code_compare(a->winner, b->winner);
    if (!order) order = syntax_span_x2_x2_compare(&a->leaves, &b->leaves);
    return order ? order : syntax_span_x2_compare(&a->condition, &b->condition);
}
struct number_arm number_arm_clone(const struct number_arm *x) {
    return *x;
}
bool number_arm_equal(const struct number_arm *a, const struct number_arm *b) {
    return a->value == b->value && a->negated == b->negated && syntax_span_x2_equal(&a->range, &b->range);
}
int number_arm_compare(const struct number_arm *a, const struct number_arm *b) {
    int order = (a->value > b->value) - (a->value < b->value);
    if (!order) order = (a->negated > b->negated) - (a->negated < b->negated);
    return order ? order : syntax_span_x2_compare(&a->range, &b->range);
}
struct fnv_build_hasher fnv_build_hasher_clone(struct fnv_build_hasher x) {
    return x;
}
bool fnv_build_hasher_equal(struct fnv_build_hasher a, struct fnv_build_hasher b) {
    (void)a;
    (void)b;
    return true;
}
int fnv_build_hasher_compare(struct fnv_build_hasher a, struct fnv_build_hasher b) {
    (void)a;
    (void)b;
    return 0;
}
struct fnv_hasher fnv_hasher_clone(const struct fnv_hasher *x) {
    return *x;
}
bool fnv_hasher_equal(const struct fnv_hasher *a, const struct fnv_hasher *b) {
    return a->value == b->value;
}
int fnv_hasher_compare(const struct fnv_hasher *a, const struct fnv_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct sharing_placed sharing_placed_clone(const struct sharing_placed *x) {
    return *x;
}
bool sharing_placed_equal(const struct sharing_placed *a, const struct sharing_placed *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SHARING_PLACED_AT:
        return a->at == b->at;
    default:
        return true;
    }
}
int sharing_placed_compare(const struct sharing_placed *a, const struct sharing_placed *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SHARING_PLACED_AT: {
        return (a->at > b->at) - (a->at < b->at);
    }
    default:
        return 0;
    }
}
struct capture_sites capture_sites_clone(struct capture_sites x) {
    return x;
}
bool capture_sites_equal(struct capture_sites a, struct capture_sites b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CAPTURE_SITES_PUBLICATION:
        return a.publication.omissions == b.publication.omissions;
    default:
        return true;
    }
}
int capture_sites_compare(struct capture_sites a, struct capture_sites b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CAPTURE_SITES_PUBLICATION: {
        return (a.publication.omissions > b.publication.omissions) - (a.publication.omissions < b.publication.omissions);
    }
    default:
        return 0;
    }
}
struct event_field event_field_clone(const struct event_field *x) {
    struct event_field copy = *x;
    copy.actions = u32_set_clone(copy.actions);
    copy.forwarded = u32_u32_set_map_clone(copy.forwarded);
    return copy;
}
bool event_field_equal(const struct event_field *a, const struct event_field *b) {
    return syntax_span_equal(a->first, b->first) && u32_set_equal(a->actions, b->actions) && u32_u32_set_map_equal(a->forwarded, b->forwarded);
}
int event_field_compare(const struct event_field *a, const struct event_field *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = u32_set_compare(a->actions, b->actions);
    return order ? order : u32_u32_set_map_compare(a->forwarded, b->forwarded);
}
struct drag_path drag_path_clone(const struct drag_path *x) {
    return *x;
}
bool drag_path_equal(const struct drag_path *a, const struct drag_path *b) {
    return slice_equal(a->text, b->text) && a->whole == b->whole && syntax_span_equal(a->span, b->span);
}
int drag_path_compare(const struct drag_path *a, const struct drag_path *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct sites_presentation sites_presentation_clone(const struct sites_presentation *x) {
    return *x;
}
bool sites_presentation_equal(const struct sites_presentation *a, const struct sites_presentation *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SITES_PRESENTATION_GROUPED:
        return slice_syntax_span_slice_pair_result_equal(&a->grouped.first, &b->grouped.first) && slice_equal(a->grouped.second, b->grouped.second);
    case SITES_PRESENTATION_LIST:
        return slice_equal(a->list, b->list);
    default:
        return true;
    }
}
int sites_presentation_compare(const struct sites_presentation *a, const struct sites_presentation *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SITES_PRESENTATION_GROUPED: {
        int order = slice_syntax_span_slice_pair_result_compare(&a->grouped.first, &b->grouped.first);
        return order ? order : slice_compare(a->grouped.second, b->grouped.second);
    }
    case SITES_PRESENTATION_LIST: {
        return slice_compare(a->list, b->list);
    }
    default:
        return 0;
    }
}
struct generated_style_id_sites_origin_pair_list generated_style_id_sites_origin_pair_list_clone(struct generated_style_id_sites_origin_pair_list x) {
    struct generated_style_id_sites_origin_pair_list copy = COPY(x);
    EACH (item, copy) *item = generated_style_id_sites_origin_pair_clone(item);
    return copy;
}
bool generated_style_id_sites_origin_pair_list_equal(struct generated_style_id_sites_origin_pair_list a, struct generated_style_id_sites_origin_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_sites_origin_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_style_id_sites_origin_pair_list_compare(struct generated_style_id_sites_origin_pair_list a, struct generated_style_id_sites_origin_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_sites_origin_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_generated_style_id_sites_origin_pair_list_pair_list slice_generated_style_id_sites_origin_pair_list_pair_list_clone(struct slice_generated_style_id_sites_origin_pair_list_pair_list x) {
    struct slice_generated_style_id_sites_origin_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_generated_style_id_sites_origin_pair_list_pair_clone(item);
    return copy;
}
bool slice_generated_style_id_sites_origin_pair_list_pair_list_equal(struct slice_generated_style_id_sites_origin_pair_list_pair_list a, struct slice_generated_style_id_sites_origin_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_generated_style_id_sites_origin_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_generated_style_id_sites_origin_pair_list_pair_list_compare(struct slice_generated_style_id_sites_origin_pair_list_pair_list a, struct slice_generated_style_id_sites_origin_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_generated_style_id_sites_origin_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct button_site button_site_clone(const struct button_site *x) {
    return *x;
}
bool button_site_equal(const struct button_site *a, const struct button_site *b) {
    return a->native == b->native && slice_option_equal(a->bare_reason, b->bare_reason) && a->migrate == b->migrate;
}
int button_site_compare(const struct button_site *a, const struct button_site *b) {
    int order = (a->native > b->native) - (a->native < b->native);
    if (!order) order = slice_option_compare(a->bare_reason, b->bare_reason);
    return order ? order : (a->migrate > b->migrate) - (a->migrate < b->migrate);
}
struct button_site_option button_site_option_clone(struct button_site_option x) {
    return x;
}
bool button_site_option_equal(struct button_site_option a, struct button_site_option b) {
    return a.some == b.some && (!a.some || button_site_equal(&a.value, &b.value));
}
int button_site_option_compare(struct button_site_option a, struct button_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return button_site_compare(&a.value, &b.value);
}
struct sites_presentation_option sites_presentation_option_clone(struct sites_presentation_option x) {
    return x;
}
bool sites_presentation_option_equal(struct sites_presentation_option a, struct sites_presentation_option b) {
    return a.some == b.some && (!a.some || sites_presentation_equal(&a.value, &b.value));
}
int sites_presentation_option_compare(struct sites_presentation_option a, struct sites_presentation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sites_presentation_compare(&a.value, &b.value);
}
struct node_site node_site_clone(const struct node_site *x) {
    struct node_site copy = *x;
    copy.slot_hosts = u32_list_clone(copy.slot_hosts);
    copy.rows = generated_style_id_sites_origin_pair_list_clone(copy.rows);
    copy.omitted = generated_style_id_syntax_span_slice_triple_list_clone(copy.omitted);
    copy.looks = slice_generated_style_id_sites_origin_pair_list_pair_list_clone(copy.looks);
    return copy;
}
bool node_site_equal(const struct node_site *a, const struct node_site *b) {
    return syntax_span_equal(a->span, b->span) && syntax_span_equal(a->end, b->end) && a->instance == b->instance && u32_option_equal(a->component_def, b->component_def) && u32_option_equal(a->parent, b->parent) && u32_list_equal(a->slot_hosts, b->slot_hosts) && generated_style_id_sites_origin_pair_list_equal(a->rows, b->rows) && generated_style_id_syntax_span_slice_triple_list_equal(a->omitted, b->omitted) && slice_generated_style_id_sites_origin_pair_list_pair_list_equal(a->looks, b->looks) && button_site_option_equal(a->button, b->button) && sites_presentation_option_equal(a->presentation, b->presentation) && slice_option_equal(a->part, b->part) && slice_option_equal(a->library, b->library);
}
int node_site_compare(const struct node_site *a, const struct node_site *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = syntax_span_compare(a->end, b->end);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    if (!order) order = u32_option_compare(a->component_def, b->component_def);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    if (!order) order = u32_list_compare(a->slot_hosts, b->slot_hosts);
    if (!order) order = generated_style_id_sites_origin_pair_list_compare(a->rows, b->rows);
    if (!order) order = generated_style_id_syntax_span_slice_triple_list_compare(a->omitted, b->omitted);
    if (!order) order = slice_generated_style_id_sites_origin_pair_list_pair_list_compare(a->looks, b->looks);
    if (!order) order = button_site_option_compare(a->button, b->button);
    if (!order) order = sites_presentation_option_compare(a->presentation, b->presentation);
    if (!order) order = slice_option_compare(a->part, b->part);
    return order ? order : slice_option_compare(a->library, b->library);
}
struct sites_declared sites_declared_clone(const struct sites_declared *x) {
    return *x;
}
bool sites_declared_equal(const struct sites_declared *a, const struct sites_declared *b) {
    return slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span) && a->instance == b->instance && slice_option_equal(a->component, b->component);
}
int sites_declared_compare(const struct sites_declared *a, const struct sites_declared *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : slice_option_compare(a->component, b->component);
}
struct sites_written sites_written_clone(const struct sites_written *x) {
    return *x;
}
bool sites_written_equal(const struct sites_written *a, const struct sites_written *b) {
    return syntax_span_equal(a->span, b->span) && slice_equal(a->name, b->name);
}
int sites_written_compare(const struct sites_written *a, const struct sites_written *b) {
    int order = syntax_span_compare(a->span, b->span);
    return order ? order : slice_compare(a->name, b->name);
}
struct sites_written_option sites_written_option_clone(struct sites_written_option x) {
    return x;
}
bool sites_written_option_equal(struct sites_written_option a, struct sites_written_option b) {
    return a.some == b.some && (!a.some || sites_written_equal(&a.value, &b.value));
}
int sites_written_option_compare(struct sites_written_option a, struct sites_written_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sites_written_compare(&a.value, &b.value);
}
struct sites_origin_list sites_origin_list_clone(struct sites_origin_list x) {
    struct sites_origin_list copy = COPY(x);
    EACH (item, copy) *item = sites_origin_clone(item);
    return copy;
}
bool sites_origin_list_equal(struct sites_origin_list a, struct sites_origin_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sites_origin_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sites_origin_list_compare(struct sites_origin_list a, struct sites_origin_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sites_origin_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sites_origin sites_origin_clone(const struct sites_origin *x) {
    struct sites_origin copy = *x;
    switch (copy.kind) {
    case SITES_ORIGIN_STATE:
        copy.state.of = copy.state.of ? BOX(sites_origin_clone(copy.state.of)) : nullptr;
        break;
    case SITES_ORIGIN_FOLDED:
        copy.folded.base = copy.folded.base ? BOX(sites_origin_clone(copy.folded.base)) : nullptr;
        copy.folded.parts = sites_origin_list_clone(copy.folded.parts);
        break;
    default:
        break;
    }
    return copy;
}
bool sites_origin_equal(const struct sites_origin *a, const struct sites_origin *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SITES_ORIGIN_OWN:
        return sites_written_option_equal(a->own, b->own);
    case SITES_ORIGIN_CLASS:
        return slice_equal(a->class.first, b->class.first) && sites_written_option_equal(a->class.second, b->class.second);
    case SITES_ORIGIN_STATE:
        return (a->state.of == b->state.of || (a->state.of && b->state.of && sites_origin_equal(a->state.of, b->state.of))) && slice_equal(a->state.state, b->state.state) && syntax_span_equal(a->state.span, b->state.span);
    case SITES_ORIGIN_FOLDED:
        return (a->folded.base == b->folded.base || (a->folded.base && b->folded.base && sites_origin_equal(a->folded.base, b->folded.base))) && sites_origin_list_equal(a->folded.parts, b->folded.parts);
    default:
        return true;
    }
}
int sites_origin_compare(const struct sites_origin *a, const struct sites_origin *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SITES_ORIGIN_OWN: {
        return sites_written_option_compare(a->own, b->own);
    }
    case SITES_ORIGIN_CLASS: {
        int order = slice_compare(a->class.first, b->class.first);
        return order ? order : sites_written_option_compare(a->class.second, b->class.second);
    }
    case SITES_ORIGIN_STATE: {
        int order = (!a->state.of || !b->state.of ? !!a->state.of - !!b->state.of : sites_origin_compare(a->state.of, b->state.of));
        if (!order) order = slice_compare(a->state.state, b->state.state);
        return order ? order : syntax_span_compare(a->state.span, b->state.span);
    }
    case SITES_ORIGIN_FOLDED: {
        int order = (!a->folded.base || !b->folded.base ? !!a->folded.base - !!b->folded.base : sites_origin_compare(a->folded.base, b->folded.base));
        return order ? order : sites_origin_list_compare(a->folded.parts, b->folded.parts);
    }
    default:
        return 0;
    }
}
struct wav wav_clone(const struct wav *x) {
    return *x;
}
bool wav_equal(const struct wav *a, const struct wav *b) {
    return a->frames == b->frames && a->rate == b->rate && a->channels == b->channels;
}
int wav_compare(const struct wav *a, const struct wav *b) {
    int order = (a->frames > b->frames) - (a->frames < b->frames);
    if (!order) order = (a->rate > b->rate) - (a->rate < b->rate);
    return order ? order : (a->channels > b->channels) - (a->channels < b->channels);
}
struct state_looks state_looks_clone(const struct state_looks *x) {
    struct state_looks copy = *x;
    copy.rows = u8_bindings_row_list_pair_list_clone(copy.rows);
    copy.sites = slice_generated_style_id_sites_origin_pair_list_pair_list_clone(copy.sites);
    copy.omissions = generated_style_id_syntax_span_slice_triple_list_clone(copy.omissions);
    return copy;
}
bool state_looks_equal(const struct state_looks *a, const struct state_looks *b) {
    return u8_bindings_row_list_pair_list_equal(a->rows, b->rows) && slice_generated_style_id_sites_origin_pair_list_pair_list_equal(a->sites, b->sites) && generated_style_id_syntax_span_slice_triple_list_equal(a->omissions, b->omissions);
}
int state_looks_compare(const struct state_looks *a, const struct state_looks *b) {
    int order = u8_bindings_row_list_pair_list_compare(a->rows, b->rows);
    if (!order) order = slice_generated_style_id_sites_origin_pair_list_pair_list_compare(a->sites, b->sites);
    return order ? order : generated_style_id_syntax_span_slice_triple_list_compare(a->omissions, b->omissions);
}
struct states_fold_list states_fold_list_clone(struct states_fold_list x) {
    struct states_fold_list copy = COPY(x);
    EACH (item, copy) *item = states_fold_clone(item);
    return copy;
}
bool states_fold_list_equal(struct states_fold_list a, struct states_fold_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(states_fold_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int states_fold_list_compare(struct states_fold_list a, struct states_fold_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = states_fold_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct states_folded states_folded_clone(const struct states_folded *x) {
    struct states_folded copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.looks = slice_ast_attr_list_pair_list_clone(copy.looks);
    copy.early = size_list_clone(copy.early);
    copy.by_class = bool_list_clone(copy.by_class);
    copy.folds = states_fold_list_clone(copy.folds);
    return copy;
}
bool states_folded_equal(const struct states_folded *a, const struct states_folded *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && slice_ast_attr_list_pair_list_equal(a->looks, b->looks) && a->disabled_look == b->disabled_look && a->class_len == b->class_len && a->base_len == b->base_len && a->pressed == b->pressed && size_list_equal(a->early, b->early) && bool_list_equal(a->by_class, b->by_class) && states_fold_list_equal(a->folds, b->folds);
}
int states_folded_compare(const struct states_folded *a, const struct states_folded *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = slice_ast_attr_list_pair_list_compare(a->looks, b->looks);
    if (!order) order = (a->disabled_look > b->disabled_look) - (a->disabled_look < b->disabled_look);
    if (!order) order = (a->class_len > b->class_len) - (a->class_len < b->class_len);
    if (!order) order = (a->base_len > b->base_len) - (a->base_len < b->base_len);
    if (!order) order = (a->pressed > b->pressed) - (a->pressed < b->pressed);
    if (!order) order = size_list_compare(a->early, b->early);
    if (!order) order = bool_list_compare(a->by_class, b->by_class);
    return order ? order : states_fold_list_compare(a->folds, b->folds);
}
struct selection_choice_option selection_choice_option_clone(struct selection_choice_option x) {
    struct selection_choice_option copy = x;
    if (copy.some) copy.value = selection_choice_clone(&copy.value);
    return copy;
}
bool selection_choice_option_equal(struct selection_choice_option a, struct selection_choice_option b) {
    return a.some == b.some && (!a.some || selection_choice_equal(&a.value, &b.value));
}
int selection_choice_option_compare(struct selection_choice_option a, struct selection_choice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return selection_choice_compare(&a.value, &b.value);
}
struct states_fold states_fold_clone(const struct states_fold *x) {
    struct states_fold copy = *x;
    copy.parts = slice_syntax_span_pair_list_clone(copy.parts);
    copy.selection = selection_choice_option_clone(copy.selection);
    return copy;
}
bool states_fold_equal(const struct states_fold *a, const struct states_fold *b) {
    return syntax_span_slice_pair_option_equal(a->base, b->base) && slice_syntax_span_pair_list_equal(a->parts, b->parts) && selection_choice_option_equal(a->selection, b->selection);
}
int states_fold_compare(const struct states_fold *a, const struct states_fold *b) {
    int order = syntax_span_slice_pair_option_compare(a->base, b->base);
    if (!order) order = slice_syntax_span_pair_list_compare(a->parts, b->parts);
    return order ? order : selection_choice_option_compare(a->selection, b->selection);
}
struct style_hosts_found style_hosts_found_clone(const struct style_hosts_found *x) {
    struct style_hosts_found copy = *x;
    copy.targets = icons_target_ref_list_clone(copy.targets);
    return copy;
}
bool style_hosts_found_equal(const struct style_hosts_found *a, const struct style_hosts_found *b) {
    return a->row == b->row && slice_option_equal(a->on, b->on) && slice_equal(a->why, b->why) && slice_equal(a->name, b->name) && syntax_span_equal(a->span, b->span) && a->line == b->line && a->count == b->count && icons_target_ref_list_equal(a->targets, b->targets);
}
int style_hosts_found_compare(const struct style_hosts_found *a, const struct style_hosts_found *b) {
    int order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = slice_option_compare(a->on, b->on);
    if (!order) order = slice_compare(a->why, b->why);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    if (!order) order = (a->count > b->count) - (a->count < b->count);
    return order ? order : icons_target_ref_list_compare(a->targets, b->targets);
}
struct slice_surface_type_pair_list slice_surface_type_pair_list_clone(struct slice_surface_type_pair_list x) {
    struct slice_surface_type_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_surface_type_pair_clone(item);
    return copy;
}
bool slice_surface_type_pair_list_equal(struct slice_surface_type_pair_list a, struct slice_surface_type_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_surface_type_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_surface_type_pair_list_compare(struct slice_surface_type_pair_list a, struct slice_surface_type_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_surface_type_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct surface_type surface_type_clone(const struct surface_type *x) {
    struct surface_type copy = *x;
    switch (copy.kind) {
    case SURFACE_TYPE_ENUM:
        copy.enum_ = slice_list_clone(copy.enum_);
        break;
    case SURFACE_TYPE_LIST:
        copy.list = copy.list ? BOX(surface_type_clone(copy.list)) : nullptr;
        break;
    case SURFACE_TYPE_RECORD:
        copy.record = slice_surface_type_pair_list_clone(copy.record);
        break;
    default:
        break;
    }
    return copy;
}
bool surface_type_equal(const struct surface_type *a, const struct surface_type *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SURFACE_TYPE_ENUM:
        return slice_list_equal(a->enum_, b->enum_);
    case SURFACE_TYPE_LIST:
        return (a->list == b->list || (a->list && b->list && surface_type_equal(a->list, b->list)));
    case SURFACE_TYPE_RECORD:
        return slice_surface_type_pair_list_equal(a->record, b->record);
    default:
        return true;
    }
}
int surface_type_compare(const struct surface_type *a, const struct surface_type *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SURFACE_TYPE_ENUM: {
        return slice_list_compare(a->enum_, b->enum_);
    }
    case SURFACE_TYPE_LIST: {
        return (!a->list || !b->list ? !!a->list - !!b->list : surface_type_compare(a->list, b->list));
    }
    case SURFACE_TYPE_RECORD: {
        return slice_surface_type_pair_list_compare(a->record, b->record);
    }
    default:
        return 0;
    }
}
struct parts parts_clone(const struct parts *x) {
    struct parts copy = *x;
    copy.content = ast_node_clone(&copy.content);
    copy.name = expr_clone(&copy.name);
    copy.action = ast_node_clone(&copy.action);
    copy.toggle = ast_attr_option_clone(copy.toggle);
    return copy;
}
bool parts_equal(const struct parts *a, const struct parts *b) {
    return ast_node_equal(&a->content, &b->content) && expr_equal(&a->name, &b->name) && ast_node_equal(&a->action, &b->action) && ast_attr_option_equal(a->toggle, b->toggle);
}
int parts_compare(const struct parts *a, const struct parts *b) {
    int order = ast_node_compare(&a->content, &b->content);
    if (!order) order = expr_compare(&a->name, &b->name);
    if (!order) order = ast_node_compare(&a->action, &b->action);
    return order ? order : ast_attr_option_compare(a->toggle, b->toggle);
}
struct swipe_rows_walk swipe_rows_walk_clone(struct swipe_rows_walk x) {
    return x;
}
bool swipe_rows_walk_equal(struct swipe_rows_walk a, struct swipe_rows_walk b) {
    return a.at == b.at && a.repeated == b.repeated && a.advise == b.advise;
}
int swipe_rows_walk_compare(struct swipe_rows_walk a, struct swipe_rows_walk b) {
    int order = (a.at > b.at) - (a.at < b.at);
    if (!order) order = (a.repeated > b.repeated) - (a.repeated < b.repeated);
    return order ? order : (a.advise > b.advise) - (a.advise < b.advise);
}
struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_clone(struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map x) {
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = lower_text_styles_text_style_option_clone(item->value);
    }
    return copy;
}
bool syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_equal(struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map a, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_u32_slice_triple_equal(&a.at[i].key, &b.at[i].key) && lower_text_styles_text_style_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_compare(struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map a, struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_u32_slice_triple_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = lower_text_styles_text_style_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tint_pass tint_pass_clone(const struct tint_pass *x) {
    struct tint_pass copy = *x;
    copy.styles = style_decl_list_clone(copy.styles);
    copy.lowered = syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_clone(copy.lowered);
    return copy;
}
bool tint_pass_equal(const struct tint_pass *a, const struct tint_pass *b) {
    return style_decl_list_equal(a->styles, b->styles) && syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_equal(a->lowered, b->lowered) && (a->made == b->made || (a->made && b->made && syntax_span_bool_option_map_equal((*a->made), (*b->made)))) && (a->seen == b->seen || (a->seen && b->seen && u32_u32_u32_triple_set_equal((*a->seen), (*b->seen)))) && (a->faces == b->faces || (a->faces && b->faces && u32_u32_u32_triple_set_equal((*a->faces), (*b->faces)))) && (a->out == b->out || (a->out && b->out && lower_error_list_equal((*a->out), (*b->out))));
}
int tint_pass_compare(const struct tint_pass *a, const struct tint_pass *b) {
    int order = style_decl_list_compare(a->styles, b->styles);
    if (!order) order = syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_compare(a->lowered, b->lowered);
    if (!order) order = (!a->made || !b->made ? !!a->made - !!b->made : syntax_span_bool_option_map_compare((*a->made), (*b->made)));
    if (!order) order = (!a->seen || !b->seen ? !!a->seen - !!b->seen : u32_u32_u32_triple_set_compare((*a->seen), (*b->seen)));
    if (!order) order = (!a->faces || !b->faces ? !!a->faces - !!b->faces : u32_u32_u32_triple_set_compare((*a->faces), (*b->faces)));
    return order ? order : (!a->out || !b->out ? !!a->out - !!b->out : lower_error_list_compare((*a->out), (*b->out)));
}
struct attr_target attr_target_clone(const struct attr_target *x) {
    struct attr_target copy = *x;
    switch (copy.kind) {
    case ATTR_TARGET_STYLES:
        copy.styles = generated_style_id_list_clone(copy.styles);
        break;
    default:
        break;
    }
    return copy;
}
bool attr_target_equal(const struct attr_target *a, const struct attr_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ATTR_TARGET_STYLES:
        return generated_style_id_list_equal(a->styles, b->styles);
    case ATTR_TARGET_PROP:
        return a->prop == b->prop;
    case ATTR_TARGET_INVERTED_BOOL_PROP:
        return a->inverted_bool_prop == b->inverted_bool_prop;
    case ATTR_TARGET_HANDLER:
        return slice_equal(a->handler, b->handler);
    default:
        return true;
    }
}
int attr_target_compare(const struct attr_target *a, const struct attr_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ATTR_TARGET_STYLES: {
        return generated_style_id_list_compare(a->styles, b->styles);
    }
    case ATTR_TARGET_PROP: {
        return (a->prop > b->prop) - (a->prop < b->prop);
    }
    case ATTR_TARGET_INVERTED_BOOL_PROP: {
        return (a->inverted_bool_prop > b->inverted_bool_prop) - (a->inverted_bool_prop < b->inverted_bool_prop);
    }
    case ATTR_TARGET_HANDLER: {
        return slice_compare(a->handler, b->handler);
    }
    default:
        return 0;
    }
}
struct tag tag_clone(const struct tag *x) {
    struct tag copy = *x;
    copy.fixed_styles = generated_style_id_slice_pair_list_clone(copy.fixed_styles);
    copy.fixed_props = generated_prop_id_slice_pair_list_clone(copy.fixed_props);
    return copy;
}
bool tag_equal(const struct tag *a, const struct tag *b) {
    return a->node_type == b->node_type && generated_style_id_slice_pair_list_equal(a->fixed_styles, b->fixed_styles) && generated_prop_id_slice_pair_list_equal(a->fixed_props, b->fixed_props) && generated_prop_id_option_equal(a->positional, b->positional);
}
int tag_compare(const struct tag *a, const struct tag *b) {
    int order = (a->node_type > b->node_type) - (a->node_type < b->node_type);
    if (!order) order = generated_style_id_slice_pair_list_compare(a->fixed_styles, b->fixed_styles);
    if (!order) order = generated_prop_id_slice_pair_list_compare(a->fixed_props, b->fixed_props);
    return order ? order : generated_prop_id_option_compare(a->positional, b->positional);
}
struct termination_input termination_input_clone(struct termination_input x) {
    return x;
}
bool termination_input_equal(struct termination_input a, struct termination_input b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TERMINATION_INPUT_REPLY:
        return a.reply == b.reply;
    case TERMINATION_INPUT_MUTATION:
        return a.mutation == b.mutation;
    case TERMINATION_INPUT_SLOT:
        return a.slot == b.slot;
    case TERMINATION_INPUT_SNAPSHOT:
        return a.snapshot == b.snapshot;
    case TERMINATION_INPUT_PERSISTED_STATE:
        return a.persisted_state == b.persisted_state;
    case TERMINATION_INPUT_CARRIED_STATE:
        return a.carried_state == b.carried_state;
    case TERMINATION_INPUT_LATE_STATE:
        return a.late_state == b.late_state;
    case TERMINATION_INPUT_LOCALE:
        return a.locale == b.locale;
    case TERMINATION_INPUT_PARAMETER:
        return a.parameter.first == b.parameter.first && a.parameter.second == b.parameter.second;
    case TERMINATION_INPUT_ROUTE_PARAMETER:
        return str_id_option_equal(a.route_parameter, b.route_parameter);
    case TERMINATION_INPUT_QUERY:
        return str_id_option_equal(a.query, b.query);
    case TERMINATION_INPUT_ROW:
        return u32_option_equal(a.row, b.row);
    default:
        return true;
    }
}
int termination_input_compare(struct termination_input a, struct termination_input b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TERMINATION_INPUT_REPLY: {
        return (a.reply > b.reply) - (a.reply < b.reply);
    }
    case TERMINATION_INPUT_MUTATION: {
        return (a.mutation > b.mutation) - (a.mutation < b.mutation);
    }
    case TERMINATION_INPUT_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    case TERMINATION_INPUT_SNAPSHOT: {
        return (a.snapshot > b.snapshot) - (a.snapshot < b.snapshot);
    }
    case TERMINATION_INPUT_PERSISTED_STATE: {
        return (a.persisted_state > b.persisted_state) - (a.persisted_state < b.persisted_state);
    }
    case TERMINATION_INPUT_CARRIED_STATE: {
        return (a.carried_state > b.carried_state) - (a.carried_state < b.carried_state);
    }
    case TERMINATION_INPUT_LATE_STATE: {
        return (a.late_state > b.late_state) - (a.late_state < b.late_state);
    }
    case TERMINATION_INPUT_LOCALE: {
        return (a.locale > b.locale) - (a.locale < b.locale);
    }
    case TERMINATION_INPUT_PARAMETER: {
        int order = (a.parameter.first > b.parameter.first) - (a.parameter.first < b.parameter.first);
        return order ? order : (a.parameter.second > b.parameter.second) - (a.parameter.second < b.parameter.second);
    }
    case TERMINATION_INPUT_ROUTE_PARAMETER: {
        return str_id_option_compare(a.route_parameter, b.route_parameter);
    }
    case TERMINATION_INPUT_QUERY: {
        return str_id_option_compare(a.query, b.query);
    }
    case TERMINATION_INPUT_ROW: {
        return u32_option_compare(a.row, b.row);
    }
    default:
        return 0;
    }
}
struct values_cause_list values_cause_list_clone(struct values_cause_list x) {
    struct values_cause_list copy = COPY(x);
    return copy;
}
bool values_cause_list_equal(struct values_cause_list a, struct values_cause_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(values_cause_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int values_cause_list_compare(struct values_cause_list a, struct values_cause_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = values_cause_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inputs inputs_clone(const struct inputs *x) {
    struct inputs copy = *x;
    copy.causes = values_cause_list_clone(copy.causes);
    return copy;
}
int inputs_compare(const struct inputs *a, const struct inputs *b) {
    int order = values_cause_list_compare(a->causes, b->causes);
    return order ? order : (a->root > b->root) - (a->root < b->root);
}
struct termination_bound termination_bound_clone(const struct termination_bound *x) {
    struct termination_bound copy = *x;
    switch (copy.kind) {
    case TERMINATION_BOUND_FROM_INPUTS:
        copy.from_inputs = inputs_clone(&copy.from_inputs);
        break;
    default:
        break;
    }
    return copy;
}
bool termination_bound_equal(const struct termination_bound *a, const struct termination_bound *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TERMINATION_BOUND_AT_MOST:
        return a->at_most == b->at_most;
    case TERMINATION_BOUND_FROM_INPUT:
        return termination_input_equal(a->from_input, b->from_input);
    case TERMINATION_BOUND_FROM_INPUTS:
        return inputs_equal(&a->from_inputs, &b->from_inputs);
    default:
        return true;
    }
}
int termination_bound_compare(const struct termination_bound *a, const struct termination_bound *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TERMINATION_BOUND_AT_MOST: {
        return (a->at_most > b->at_most) - (a->at_most < b->at_most);
    }
    case TERMINATION_BOUND_FROM_INPUT: {
        return termination_input_compare(a->from_input, b->from_input);
    }
    case TERMINATION_BOUND_FROM_INPUTS: {
        return inputs_compare(&a->from_inputs, &b->from_inputs);
    }
    default:
        return 0;
    }
}
struct termination_site termination_site_clone(struct termination_site x) {
    return x;
}
bool termination_site_equal(struct termination_site a, struct termination_site b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TERMINATION_SITE_ACTION:
        return a.action == b.action;
    case TERMINATION_SITE_DERIVE:
        return a.derive == b.derive;
    case TERMINATION_SITE_STATE:
        return a.state == b.state;
    case TERMINATION_SITE_HANDLER:
        return a.handler.first == b.handler.first && a.handler.second == b.handler.second;
    case TERMINATION_SITE_TIMER:
        return a.timer == b.timer;
    case TERMINATION_SITE_SEQUENCE:
        return a.sequence == b.sequence;
    case TERMINATION_SITE_RESOURCE:
        return a.resource == b.resource;
    case TERMINATION_SITE_RENDER_REGION:
        return a.render_region == b.render_region;
    case TERMINATION_SITE_RENDER_NODE:
        return a.render_node == b.render_node;
    default:
        return true;
    }
}
int termination_site_compare(struct termination_site a, struct termination_site b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TERMINATION_SITE_ACTION: {
        return (a.action > b.action) - (a.action < b.action);
    }
    case TERMINATION_SITE_DERIVE: {
        return (a.derive > b.derive) - (a.derive < b.derive);
    }
    case TERMINATION_SITE_STATE: {
        return (a.state > b.state) - (a.state < b.state);
    }
    case TERMINATION_SITE_HANDLER: {
        int order = (a.handler.first > b.handler.first) - (a.handler.first < b.handler.first);
        return order ? order : (a.handler.second > b.handler.second) - (a.handler.second < b.handler.second);
    }
    case TERMINATION_SITE_TIMER: {
        return (a.timer > b.timer) - (a.timer < b.timer);
    }
    case TERMINATION_SITE_SEQUENCE: {
        return (a.sequence > b.sequence) - (a.sequence < b.sequence);
    }
    case TERMINATION_SITE_RESOURCE: {
        return (a.resource > b.resource) - (a.resource < b.resource);
    }
    case TERMINATION_SITE_RENDER_REGION: {
        return (a.render_region > b.render_region) - (a.render_region < b.render_region);
    }
    case TERMINATION_SITE_RENDER_NODE: {
        return (a.render_node > b.render_node) - (a.render_node < b.render_node);
    }
    default:
        return 0;
    }
}
struct remedies remedies_clone(struct remedies x) {
    return x;
}
bool remedies_equal(struct remedies a, struct remedies b) {
    return a.value == b.value;
}
int remedies_compare(struct remedies a, struct remedies b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct site_bound site_bound_clone(const struct site_bound *x) {
    struct site_bound copy = *x;
    copy.steps = termination_bound_clone(&copy.steps);
    copy.instances = termination_bound_clone(&copy.instances);
    return copy;
}
bool site_bound_equal(const struct site_bound *a, const struct site_bound *b) {
    return termination_site_equal(a->site, b->site) && termination_bound_equal(&a->steps, &b->steps) && termination_bound_equal(&a->instances, &b->instances) && a->assumptions == b->assumptions && remedies_equal(a->remedies, b->remedies) && remedies_equal(a->row_remedies, b->row_remedies) && u64_option_equal(a->rows, b->rows) && u32_option_equal(a->repeated, b->repeated);
}
int site_bound_compare(const struct site_bound *a, const struct site_bound *b) {
    int order = termination_site_compare(a->site, b->site);
    if (!order) order = termination_bound_compare(&a->steps, &b->steps);
    if (!order) order = termination_bound_compare(&a->instances, &b->instances);
    if (!order) order = (a->assumptions > b->assumptions) - (a->assumptions < b->assumptions);
    if (!order) order = remedies_compare(a->remedies, b->remedies);
    if (!order) order = remedies_compare(a->row_remedies, b->row_remedies);
    if (!order) order = u64_option_compare(a->rows, b->rows);
    return order ? order : u32_option_compare(a->repeated, b->repeated);
}
struct site_bound_list site_bound_list_clone(struct site_bound_list x) {
    struct site_bound_list copy = COPY(x);
    EACH (item, copy) *item = site_bound_clone(item);
    return copy;
}
bool site_bound_list_equal(struct site_bound_list a, struct site_bound_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(site_bound_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int site_bound_list_compare(struct site_bound_list a, struct site_bound_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = site_bound_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct visits visits_clone(const struct visits *x) {
    return *x;
}
bool visits_equal(const struct visits *a, const struct visits *b) {
    (void)a;
    (void)b;
    return true;
}
int visits_compare(const struct visits *a, const struct visits *b) {
    (void)a;
    (void)b;
    return 0;
}
struct body_counts body_counts_clone(const struct body_counts *x) {
    return *x;
}
bool body_counts_equal(const struct body_counts *a, const struct body_counts *b) {
    return size_x16_equal(&a->value, &b->value);
}
int body_counts_compare(const struct body_counts *a, const struct body_counts *b) {
    return size_x16_compare(&a->value, &b->value);
}
struct coverage coverage_clone(const struct coverage *x) {
    return *x;
}
bool coverage_equal(const struct coverage *a, const struct coverage *b) {
    return body_counts_equal(&a->expected, &b->expected) && body_counts_equal(&a->visited, &b->visited);
}
int coverage_compare(const struct coverage *a, const struct coverage *b) {
    int order = body_counts_compare(&a->expected, &b->expected);
    return order ? order : body_counts_compare(&a->visited, &b->visited);
}
struct termination_check termination_check_clone(const struct termination_check *x) {
    struct termination_check copy = *x;
    copy.bounds = site_bound_list_clone(copy.bounds);
    return copy;
}
bool termination_check_equal(const struct termination_check *a, const struct termination_check *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && site_bound_list_equal(a->bounds, b->bounds) && visits_equal(&a->visits, &b->visits) && a->iteration_sites == b->iteration_sites && coverage_equal(&a->coverage, &b->coverage);
}
int termination_check_compare(const struct termination_check *a, const struct termination_check *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = site_bound_list_compare(a->bounds, b->bounds);
    if (!order) order = visits_compare(&a->visits, &b->visits);
    if (!order) order = (a->iteration_sites > b->iteration_sites) - (a->iteration_sites < b->iteration_sites);
    return order ? order : coverage_compare(&a->coverage, &b->coverage);
}
struct values_form values_form_clone(struct values_form x) {
    return x;
}
bool values_form_equal(struct values_form a, struct values_form b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VALUES_FORM_TYPED:
        return a.typed == b.typed;
    case VALUES_FORM_LIST:
        return a.list == b.list;
    case VALUES_FORM_OPTION:
        return a.option == b.option;
    case VALUES_FORM_RECORD:
        return a.record.first == b.record.first && a.record.second == b.record.second;
    default:
        return true;
    }
}
int values_form_compare(struct values_form a, struct values_form b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VALUES_FORM_TYPED: {
        return (a.typed > b.typed) - (a.typed < b.typed);
    }
    case VALUES_FORM_LIST: {
        return (a.list > b.list) - (a.list < b.list);
    }
    case VALUES_FORM_OPTION: {
        return (a.option > b.option) - (a.option < b.option);
    }
    case VALUES_FORM_RECORD: {
        int order = (a.record.first > b.record.first) - (a.record.first < b.record.first);
        return order ? order : (a.record.second > b.record.second) - (a.record.second < b.record.second);
    }
    default:
        return 0;
    }
}
struct values_literal values_literal_clone(struct values_literal x) {
    return x;
}
int values_literal_compare(struct values_literal a, struct values_literal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VALUES_LITERAL_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case VALUES_LITERAL_TEXT: {
        return str_id_compare(a.text, b.text);
    }
    default:
        return 0;
    }
}
struct lower_values_value lower_values_value_clone(const struct lower_values_value *x) {
    return *x;
}
bool lower_values_value_equal(const struct lower_values_value *a, const struct lower_values_value *b) {
    return a->size == b->size && values_form_equal(a->form, b->form) && termination_input_equal(a->input, b->input) && values_literal_equal(a->literal, b->literal);
}
int lower_values_value_compare(const struct lower_values_value *a, const struct lower_values_value *b) {
    int order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = values_form_compare(a->form, b->form);
    if (!order) order = termination_input_compare(a->input, b->input);
    return order ? order : values_literal_compare(a->literal, b->literal);
}
struct lower_values_value_option lower_values_value_option_clone(struct lower_values_value_option x) {
    return x;
}
bool lower_values_value_option_equal(struct lower_values_value_option a, struct lower_values_value_option b) {
    return a.some == b.some && (!a.some || lower_values_value_equal(&a.value, &b.value));
}
int lower_values_value_option_compare(struct lower_values_value_option a, struct lower_values_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_values_value_compare(&a.value, &b.value);
}
struct termination_input_option termination_input_option_clone(struct termination_input_option x) {
    return x;
}
bool termination_input_option_equal(struct termination_input_option a, struct termination_input_option b) {
    return a.some == b.some && (!a.some || termination_input_equal(a.value, b.value));
}
int termination_input_option_compare(struct termination_input_option a, struct termination_input_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return termination_input_compare(a.value, b.value);
}
struct termination_slot termination_slot_clone(const struct termination_slot *x) {
    return *x;
}
bool termination_slot_equal(const struct termination_slot *a, const struct termination_slot *b) {
    return lower_values_value_equal(&a->value, &b->value) && a->writes == b->writes && lower_values_value_option_equal(a->writer_shape, b->writer_shape) && termination_input_option_equal(a->external, b->external);
}
int termination_slot_compare(const struct termination_slot *a, const struct termination_slot *b) {
    int order = lower_values_value_compare(&a->value, &b->value);
    if (!order) order = (a->writes > b->writes) - (a->writes < b->writes);
    if (!order) order = lower_values_value_option_compare(a->writer_shape, b->writer_shape);
    return order ? order : termination_input_option_compare(a->external, b->external);
}
struct code_frame_list code_frame_list_clone(struct code_frame_list x) {
    struct code_frame_list copy = COPY(x);
    return copy;
}
bool code_frame_list_equal(struct code_frame_list a, struct code_frame_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(code_frame_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int code_frame_list_compare(struct code_frame_list a, struct code_frame_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = code_frame_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct render_scope render_scope_clone(const struct render_scope *x) {
    struct render_scope copy = *x;
    copy.frames = code_frame_list_clone(copy.frames);
    return copy;
}
bool render_scope_equal(const struct render_scope *a, const struct render_scope *b) {
    return code_frame_list_equal(a->frames, b->frames) && a->instances == b->instances;
}
int render_scope_compare(const struct render_scope *a, const struct render_scope *b) {
    int order = code_frame_list_compare(a->frames, b->frames);
    return order ? order : (a->instances > b->instances) - (a->instances < b->instances);
}
struct term_list term_list_clone(struct term_list x) {
    struct term_list copy = COPY(x);
    return copy;
}
bool term_list_equal(struct term_list a, struct term_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(term_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int term_list_compare(struct term_list a, struct term_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = term_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct values_visit_list values_visit_list_clone(struct values_visit_list x) {
    struct values_visit_list copy = COPY(x);
    return copy;
}
bool values_visit_list_equal(struct values_visit_list a, struct values_visit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(values_visit_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int values_visit_list_compare(struct values_visit_list a, struct values_visit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = values_visit_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct remedies_list remedies_list_clone(struct remedies_list x) {
    struct remedies_list copy = COPY(x);
    return copy;
}
bool remedies_list_equal(struct remedies_list a, struct remedies_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(remedies_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int remedies_list_compare(struct remedies_list a, struct remedies_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = remedies_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_option_remedy_u64_option_list_triple_list u64_option_remedy_u64_option_list_triple_list_clone(struct u64_option_remedy_u64_option_list_triple_list x) {
    struct u64_option_remedy_u64_option_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = u64_option_remedy_u64_option_list_triple_clone(item);
    return copy;
}
bool u64_option_remedy_u64_option_list_triple_list_equal(struct u64_option_remedy_u64_option_list_triple_list a, struct u64_option_remedy_u64_option_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_option_remedy_u64_option_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_option_remedy_u64_option_list_triple_list_compare(struct u64_option_remedy_u64_option_list_triple_list a, struct u64_option_remedy_u64_option_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_option_remedy_u64_option_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_values_open_map size_values_open_map_clone(struct size_values_open_map x) {
    struct size_values_open_map copy = COPY(x);
    return copy;
}
bool size_values_open_map_equal(struct size_values_open_map a, struct size_values_open_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int size_values_open_map_compare(struct size_values_open_map a, struct size_values_open_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct termination_input_size_map termination_input_size_map_clone(struct termination_input_size_map x) {
    struct termination_input_size_map copy = COPY(x);
    return copy;
}
bool termination_input_size_map_equal(struct termination_input_size_map a, struct termination_input_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(termination_input_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int termination_input_size_map_compare(struct termination_input_size_map a, struct termination_input_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = termination_input_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct values_graph values_graph_clone(const struct values_graph *x) {
    struct values_graph copy = *x;
    copy.terms = term_list_clone(copy.terms);
    copy.visits = values_visit_list_clone(copy.visits);
    copy.remedies = remedies_list_clone(copy.remedies);
    copy.order = size_list_clone(copy.order);
    copy.trials = u64_option_remedy_u64_option_list_triple_list_clone(copy.trials);
    copy.open = size_values_open_map_clone(copy.open);
    copy.lengths = u64_option_list_list_clone(copy.lengths);
    copy.repeated = u32_option_list_clone(copy.repeated);
    copy.causes = values_cause_list_clone(copy.causes);
    copy.leaves = termination_input_size_map_clone(copy.leaves);
    return copy;
}
bool values_graph_equal(const struct values_graph *a, const struct values_graph *b) {
    return term_list_equal(a->terms, b->terms) && values_visit_list_equal(a->visits, b->visits) && remedies_list_equal(a->remedies, b->remedies) && size_list_equal(a->order, b->order) && u64_option_remedy_u64_option_list_triple_list_equal(a->trials, b->trials) && size_values_open_map_equal(a->open, b->open) && u64_option_list_list_equal(a->lengths, b->lengths) && u32_option_list_equal(a->repeated, b->repeated) && values_cause_list_equal(a->causes, b->causes) && termination_input_size_map_equal(a->leaves, b->leaves) && visits_equal(&a->work, &b->work);
}
int values_graph_compare(const struct values_graph *a, const struct values_graph *b) {
    int order = term_list_compare(a->terms, b->terms);
    if (!order) order = values_visit_list_compare(a->visits, b->visits);
    if (!order) order = remedies_list_compare(a->remedies, b->remedies);
    if (!order) order = size_list_compare(a->order, b->order);
    if (!order) order = u64_option_remedy_u64_option_list_triple_list_compare(a->trials, b->trials);
    if (!order) order = size_values_open_map_compare(a->open, b->open);
    if (!order) order = u64_option_list_list_compare(a->lengths, b->lengths);
    if (!order) order = u32_option_list_compare(a->repeated, b->repeated);
    if (!order) order = values_cause_list_compare(a->causes, b->causes);
    if (!order) order = termination_input_size_map_compare(a->leaves, b->leaves);
    return order ? order : visits_compare(&a->work, &b->work);
}
struct lower_values_value_list lower_values_value_list_clone(struct lower_values_value_list x) {
    struct lower_values_value_list copy = COPY(x);
    return copy;
}
bool lower_values_value_list_equal(struct lower_values_value_list a, struct lower_values_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_values_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_values_value_list_compare(struct lower_values_value_list a, struct lower_values_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_values_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_cached_map u32_u32_pair_cached_map_clone(struct u32_u32_pair_cached_map x) {
    struct u32_u32_pair_cached_map copy = COPY(x);
    EACH (item, copy) {
        item->value = cached_clone(&item->value);
    }
    return copy;
}
bool u32_u32_pair_cached_map_equal(struct u32_u32_pair_cached_map a, struct u32_u32_pair_cached_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && cached_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u32_pair_cached_map_compare(struct u32_u32_pair_cached_map a, struct u32_u32_pair_cached_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = cached_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct termination_slot_list termination_slot_list_clone(struct termination_slot_list x) {
    struct termination_slot_list copy = COPY(x);
    return copy;
}
bool termination_slot_list_equal(struct termination_slot_list a, struct termination_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(termination_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int termination_slot_list_compare(struct termination_slot_list a, struct termination_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = termination_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct evaluation_list evaluation_list_clone(struct evaluation_list x) {
    struct evaluation_list copy = COPY(x);
    return copy;
}
bool evaluation_list_equal(struct evaluation_list a, struct evaluation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(evaluation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int evaluation_list_compare(struct evaluation_list a, struct evaluation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = evaluation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct render_scope_option_list render_scope_option_list_clone(struct render_scope_option_list x) {
    struct render_scope_option_list copy = COPY(x);
    EACH (item, copy) *item = render_scope_option_clone((*item));
    return copy;
}
bool render_scope_option_list_equal(struct render_scope_option_list a, struct render_scope_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(render_scope_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int render_scope_option_list_compare(struct render_scope_option_list a, struct render_scope_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = render_scope_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct termination_site_size_size_triple_list termination_site_size_size_triple_list_clone(struct termination_site_size_size_triple_list x) {
    struct termination_site_size_size_triple_list copy = COPY(x);
    return copy;
}
bool termination_site_size_size_triple_list_equal(struct termination_site_size_size_triple_list a, struct termination_site_size_size_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(termination_site_size_size_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int termination_site_size_size_triple_list_compare(struct termination_site_size_size_triple_list a, struct termination_site_size_size_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = termination_site_size_size_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct coverage_kind_u64_pair_set coverage_kind_u64_pair_set_clone(struct coverage_kind_u64_pair_set x) {
    struct coverage_kind_u64_pair_set copy = COPY(x);
    return copy;
}
bool coverage_kind_u64_pair_set_equal(struct coverage_kind_u64_pair_set a, struct coverage_kind_u64_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(coverage_kind_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int coverage_kind_u64_pair_set_compare(struct coverage_kind_u64_pair_set a, struct coverage_kind_u64_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = coverage_kind_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct visited visited_clone(const struct visited *x) {
    struct visited copy = *x;
    copy.bodies = coverage_kind_u64_pair_set_clone(copy.bodies);
    return copy;
}
bool visited_equal(const struct visited *a, const struct visited *b) {
    return coverage_kind_u64_pair_set_equal(a->bodies, b->bodies) && body_counts_equal(&a->counts, &b->counts);
}
int visited_compare(const struct visited *a, const struct visited *b) {
    int order = coverage_kind_u64_pair_set_compare(a->bodies, b->bodies);
    return order ? order : body_counts_compare(&a->counts, &b->counts);
}
struct visited_option visited_option_clone(struct visited_option x) {
    struct visited_option copy = x;
    if (copy.some) copy.value = visited_clone(&copy.value);
    return copy;
}
bool visited_option_equal(struct visited_option a, struct visited_option b) {
    return a.some == b.some && (!a.some || visited_equal(&a.value, &b.value));
}
int visited_option_compare(struct visited_option a, struct visited_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return visited_compare(&a.value, &b.value);
}
struct termination_pass termination_pass_clone(const struct termination_pass *x) {
    struct termination_pass copy = *x;
    copy.graph = values_graph_clone(&copy.graph);
    copy.text_sizes = str_id_size_map_clone(copy.text_sizes);
    copy.values = lower_values_value_list_clone(copy.values);
    copy.code_cache = u32_u32_pair_cached_map_clone(copy.code_cache);
    copy.slots = termination_slot_list_clone(copy.slots);
    copy.owned_slots = u32_list_list_clone(copy.owned_slots);
    copy.derives = evaluation_list_clone(copy.derives);
    copy.resources = lower_values_value_list_clone(copy.resources);
    copy.scopes = render_scope_option_list_clone(copy.scopes);
    copy.sites = termination_site_size_size_triple_list_clone(copy.sites);
    copy.iterations = u32_set_option_clone(copy.iterations);
    copy.visited = visited_option_clone(copy.visited);
    return copy;
}
bool termination_pass_equal(const struct termination_pass *a, const struct termination_pass *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && values_graph_equal(&a->graph, &b->graph) && str_id_size_map_equal(a->text_sizes, b->text_sizes) && lower_values_value_list_equal(a->values, b->values) && u32_u32_pair_cached_map_equal(a->code_cache, b->code_cache) && termination_slot_list_equal(a->slots, b->slots) && u32_list_list_equal(a->owned_slots, b->owned_slots) && a->collecting_writer_shapes == b->collecting_writer_shapes && evaluation_list_equal(a->derives, b->derives) && lower_values_value_list_equal(a->resources, b->resources) && render_scope_option_list_equal(a->scopes, b->scopes) && termination_site_size_size_triple_list_equal(a->sites, b->sites) && u32_set_option_equal(a->iterations, b->iterations) && visited_option_equal(a->visited, b->visited) && a->render_bindings == b->render_bindings && termination_input_option_equal(a->analysis_limit, b->analysis_limit);
}
int termination_pass_compare(const struct termination_pass *a, const struct termination_pass *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = values_graph_compare(&a->graph, &b->graph);
    if (!order) order = str_id_size_map_compare(a->text_sizes, b->text_sizes);
    if (!order) order = lower_values_value_list_compare(a->values, b->values);
    if (!order) order = u32_u32_pair_cached_map_compare(a->code_cache, b->code_cache);
    if (!order) order = termination_slot_list_compare(a->slots, b->slots);
    if (!order) order = u32_list_list_compare(a->owned_slots, b->owned_slots);
    if (!order) order = (a->collecting_writer_shapes > b->collecting_writer_shapes) - (a->collecting_writer_shapes < b->collecting_writer_shapes);
    if (!order) order = evaluation_list_compare(a->derives, b->derives);
    if (!order) order = lower_values_value_list_compare(a->resources, b->resources);
    if (!order) order = render_scope_option_list_compare(a->scopes, b->scopes);
    if (!order) order = termination_site_size_size_triple_list_compare(a->sites, b->sites);
    if (!order) order = u32_set_option_compare(a->iterations, b->iterations);
    if (!order) order = visited_option_compare(a->visited, b->visited);
    if (!order) order = (a->render_bindings > b->render_bindings) - (a->render_bindings < b->render_bindings);
    return order ? order : termination_input_option_compare(a->analysis_limit, b->analysis_limit);
}
struct code_frame code_frame_clone(const struct code_frame *x) {
    return *x;
}
bool code_frame_equal(const struct code_frame *a, const struct code_frame *b) {
    return a->region == b->region && lower_values_value_equal(&a->item, &b->item) && lower_values_value_equal(&a->index, &b->index) && lower_values_value_equal(&a->bound, &b->bound);
}
int code_frame_compare(const struct code_frame *a, const struct code_frame *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = lower_values_value_compare(&a->item, &b->item);
    if (!order) order = lower_values_value_compare(&a->index, &b->index);
    return order ? order : lower_values_value_compare(&a->bound, &b->bound);
}
struct u32_lower_values_value_pair u32_lower_values_value_pair_clone(const struct u32_lower_values_value_pair *x) {
    return *x;
}
bool u32_lower_values_value_pair_equal(const struct u32_lower_values_value_pair *a, const struct u32_lower_values_value_pair *b) {
    return a->first == b->first && lower_values_value_equal(&a->second, &b->second);
}
int u32_lower_values_value_pair_compare(const struct u32_lower_values_value_pair *a, const struct u32_lower_values_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : lower_values_value_compare(&a->second, &b->second);
}
struct u32_lower_values_value_pair_option u32_lower_values_value_pair_option_clone(struct u32_lower_values_value_pair_option x) {
    return x;
}
bool u32_lower_values_value_pair_option_equal(struct u32_lower_values_value_pair_option a, struct u32_lower_values_value_pair_option b) {
    return a.some == b.some && (!a.some || u32_lower_values_value_pair_equal(&a.value, &b.value));
}
int u32_lower_values_value_pair_option_compare(struct u32_lower_values_value_pair_option a, struct u32_lower_values_value_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_lower_values_value_pair_compare(&a.value, &b.value);
}
struct lower_code_scope lower_code_scope_clone(const struct lower_code_scope *x) {
    struct lower_code_scope copy = *x;
    copy.frames = code_frame_list_clone(copy.frames);
    return copy;
}
bool lower_code_scope_equal(const struct lower_code_scope *a, const struct lower_code_scope *b) {
    return u32_option_equal(a->action, b->action) && code_frame_list_equal(a->frames, b->frames) && u32_lower_values_value_pair_option_equal(a->member, b->member) && size_option_equal(a->previous_cursor, b->previous_cursor) && a->code_offset == b->code_offset;
}
int lower_code_scope_compare(const struct lower_code_scope *a, const struct lower_code_scope *b) {
    int order = u32_option_compare(a->action, b->action);
    if (!order) order = code_frame_list_compare(a->frames, b->frames);
    if (!order) order = u32_lower_values_value_pair_option_compare(a->member, b->member);
    if (!order) order = size_option_compare(a->previous_cursor, b->previous_cursor);
    return order ? order : (a->code_offset > b->code_offset) - (a->code_offset < b->code_offset);
}
struct evaluation evaluation_clone(const struct evaluation *x) {
    return *x;
}
bool evaluation_equal(const struct evaluation *a, const struct evaluation *b) {
    return lower_values_value_equal(&a->value, &b->value) && a->steps == b->steps;
}
int evaluation_compare(const struct evaluation *a, const struct evaluation *b) {
    int order = lower_values_value_compare(&a->value, &b->value);
    return order ? order : (a->steps > b->steps) - (a->steps < b->steps);
}
struct scope_key scope_key_clone(struct scope_key x) {
    return x;
}
bool scope_key_equal(struct scope_key a, struct scope_key b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCOPE_KEY_ROW:
        return a.row == b.row;
    case SCOPE_KEY_ACTION:
        return a.action == b.action;
    case SCOPE_KEY_MEMBER:
        return a.member == b.member;
    case SCOPE_KEY_CONTINUATION:
        return a.continuation == b.continuation;
    default:
        return true;
    }
}
int scope_key_compare(struct scope_key a, struct scope_key b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCOPE_KEY_ROW: {
        return (a.row > b.row) - (a.row < b.row);
    }
    case SCOPE_KEY_ACTION: {
        return (a.action > b.action) - (a.action < b.action);
    }
    case SCOPE_KEY_MEMBER: {
        return (a.member > b.member) - (a.member < b.member);
    }
    case SCOPE_KEY_CONTINUATION: {
        return (a.continuation > b.continuation) - (a.continuation < b.continuation);
    }
    default:
        return 0;
    }
}
struct scope_key_evaluation_termination_input_result_map scope_key_evaluation_termination_input_result_map_clone(struct scope_key_evaluation_termination_input_result_map x) {
    struct scope_key_evaluation_termination_input_result_map copy = COPY(x);
    return copy;
}
bool scope_key_evaluation_termination_input_result_map_equal(struct scope_key_evaluation_termination_input_result_map a, struct scope_key_evaluation_termination_input_result_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scope_key_equal(a.at[i].key, b.at[i].key) && evaluation_termination_input_result_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int scope_key_evaluation_termination_input_result_map_compare(struct scope_key_evaluation_termination_input_result_map a, struct scope_key_evaluation_termination_input_result_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scope_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = evaluation_termination_input_result_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct evaluation_termination_input_result evaluation_termination_input_result_clone(const struct evaluation_termination_input_result *x) {
    return *x;
}
bool evaluation_termination_input_result_equal(const struct evaluation_termination_input_result *a, const struct evaluation_termination_input_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? evaluation_equal(&a->value, &b->value) : termination_input_equal(a->error, b->error);
}
int evaluation_termination_input_result_compare(const struct evaluation_termination_input_result *a, const struct evaluation_termination_input_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? evaluation_compare(&a->value, &b->value) : termination_input_compare(a->error, b->error);
}
struct evaluation_termination_input_result_option evaluation_termination_input_result_option_clone(struct evaluation_termination_input_result_option x) {
    return x;
}
bool evaluation_termination_input_result_option_equal(struct evaluation_termination_input_result_option a, struct evaluation_termination_input_result_option b) {
    return a.some == b.some && (!a.some || evaluation_termination_input_result_equal(&a.value, &b.value));
}
int evaluation_termination_input_result_option_compare(struct evaluation_termination_input_result_option a, struct evaluation_termination_input_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return evaluation_termination_input_result_compare(&a.value, &b.value);
}
struct cached cached_clone(const struct cached *x) {
    struct cached copy = *x;
    copy.scopes = scope_key_evaluation_termination_input_result_map_clone(copy.scopes);
    return copy;
}
bool cached_equal(const struct cached *a, const struct cached *b) {
    return scope_key_evaluation_termination_input_result_map_equal(a->scopes, b->scopes) && evaluation_termination_input_result_option_equal(a->general, b->general);
}
int cached_compare(const struct cached *a, const struct cached *b) {
    int order = scope_key_evaluation_termination_input_result_map_compare(a->scopes, b->scopes);
    return order ? order : evaluation_termination_input_result_option_compare(a->general, b->general);
}
struct code_state code_state_clone(const struct code_state *x) {
    struct code_state copy = *x;
    copy.stack = lower_values_value_list_clone(copy.stack);
    copy.locals = lower_values_value_list_clone(copy.locals);
    return copy;
}
bool code_state_equal(const struct code_state *a, const struct code_state *b) {
    return lower_values_value_list_equal(a->stack, b->stack) && lower_values_value_list_equal(a->locals, b->locals) && a->steps == b->steps;
}
int code_state_compare(const struct code_state *a, const struct code_state *b) {
    int order = lower_values_value_list_compare(a->stack, b->stack);
    if (!order) order = lower_values_value_list_compare(a->locals, b->locals);
    return order ? order : (a->steps > b->steps) - (a->steps < b->steps);
}
struct code_page code_page_clone(struct code_page x) {
    return x;
}
bool code_page_equal(struct code_page a, struct code_page b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CODE_PAGE_START:
        return a.start == b.start;
    case CODE_PAGE_REPEATED:
        return a.repeated == b.repeated;
    case CODE_PAGE_WIDTH:
        return a.width == b.width;
    case CODE_PAGE_END:
        return a.end == b.end;
    default:
        return true;
    }
}
int code_page_compare(struct code_page a, struct code_page b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CODE_PAGE_START: {
        return (a.start > b.start) - (a.start < b.start);
    }
    case CODE_PAGE_REPEATED: {
        return (a.repeated > b.repeated) - (a.repeated < b.repeated);
    }
    case CODE_PAGE_WIDTH: {
        return (a.width > b.width) - (a.width < b.width);
    }
    case CODE_PAGE_END: {
        return (a.end > b.end) - (a.end < b.end);
    }
    default:
        return 0;
    }
}
struct code_instruction code_instruction_clone(const struct code_instruction *x) {
    return *x;
}
bool code_instruction_equal(const struct code_instruction *a, const struct code_instruction *b) {
    return a->op == b->op && u32_x3_equal(&a->args, &b->args) && a->number == b->number;
}
int code_instruction_compare(const struct code_instruction *a, const struct code_instruction *b) {
    int order = (a->op > b->op) - (a->op < b->op);
    if (!order) order = u32_x3_compare(&a->args, &b->args);
    return order ? order : (a->number > b->number) - (a->number < b->number);
}
struct inputs_node inputs_node_clone(const struct inputs_node *x) {
    return *x;
}
bool inputs_node_equal(const struct inputs_node *a, const struct inputs_node *b) {
    return a->panel == b->panel && bool_option_equal(a->navigation, b->navigation) && a->children == b->children;
}
int inputs_node_compare(const struct inputs_node *a, const struct inputs_node *b) {
    int order = (a->panel > b->panel) - (a->panel < b->panel);
    if (!order) order = bool_option_compare(a->navigation, b->navigation);
    return order ? order : (a->children > b->children) - (a->children < b->children);
}
struct values_cause values_cause_clone(struct values_cause x) {
    return x;
}
bool values_cause_equal(struct values_cause a, struct values_cause b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VALUES_CAUSE_INPUT:
        return termination_input_equal(a.input, b.input);
    case VALUES_CAUSE_BOTH:
        return a.both.first == b.both.first && a.both.second == b.both.second;
    default:
        return true;
    }
}
int values_cause_compare(struct values_cause a, struct values_cause b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VALUES_CAUSE_INPUT: {
        return termination_input_compare(a.input, b.input);
    }
    case VALUES_CAUSE_BOTH: {
        int order = (a.both.first > b.both.first) - (a.both.first < b.both.first);
        return order ? order : (a.both.second > b.both.second) - (a.both.second < b.both.second);
    }
    default:
        return 0;
    }
}
struct estimate estimate_clone(struct estimate x) {
    return x;
}
bool estimate_equal(struct estimate a, struct estimate b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ESTIMATE_AT_MOST:
        return a.at_most == b.at_most;
    case ESTIMATE_MISSING:
        return a.missing == b.missing;
    default:
        return true;
    }
}
int estimate_compare(struct estimate a, struct estimate b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ESTIMATE_AT_MOST: {
        return (a.at_most > b.at_most) - (a.at_most < b.at_most);
    }
    case ESTIMATE_MISSING: {
        return (a.missing > b.missing) - (a.missing < b.missing);
    }
    default:
        return 0;
    }
}
struct term term_clone(const struct term *x) {
    return *x;
}
bool term_equal(const struct term *a, const struct term *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TERM_BOUND:
        return estimate_equal(a->bound, b->bound);
    case TERM_PAIR:
        return a->pair.first == b->pair.first && a->pair.second == b->pair.second && a->pair.third == b->pair.third;
    case TERM_LINK:
        return a->link.first == b->link.first && termination_input_equal(a->link.second, b->link.second);
    case TERM_PROJECT:
        return a->project.first == b->project.first && termination_input_equal(a->project.second, b->project.second);
    case TERM_CHARGED:
        return a->charged.first == b->charged.first && a->charged.second == b->charged.second;
    case TERM_ROWS:
        return a->rows.first == b->rows.first && a->rows.second == b->rows.second;
    case TERM_RANGE_SIZE:
        return a->range_size == b->range_size;
    case TERM_SPLIT_TEXT:
        return a->split_text == b->split_text;
    case TERM_REPEATED:
        return a->repeated.first == b->repeated.first && a->repeated.second == b->repeated.second;
    default:
        return true;
    }
}
int term_compare(const struct term *a, const struct term *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TERM_BOUND: {
        return estimate_compare(a->bound, b->bound);
    }
    case TERM_PAIR: {
        int order = (a->pair.first > b->pair.first) - (a->pair.first < b->pair.first);
        if (!order) order = (a->pair.second > b->pair.second) - (a->pair.second < b->pair.second);
        return order ? order : (a->pair.third > b->pair.third) - (a->pair.third < b->pair.third);
    }
    case TERM_LINK: {
        int order = (a->link.first > b->link.first) - (a->link.first < b->link.first);
        return order ? order : termination_input_compare(a->link.second, b->link.second);
    }
    case TERM_PROJECT: {
        int order = (a->project.first > b->project.first) - (a->project.first < b->project.first);
        return order ? order : termination_input_compare(a->project.second, b->project.second);
    }
    case TERM_CHARGED: {
        int order = (a->charged.first > b->charged.first) - (a->charged.first < b->charged.first);
        return order ? order : (a->charged.second > b->charged.second) - (a->charged.second < b->charged.second);
    }
    case TERM_ROWS: {
        int order = (a->rows.first > b->rows.first) - (a->rows.first < b->rows.first);
        return order ? order : (a->rows.second > b->rows.second) - (a->rows.second < b->rows.second);
    }
    case TERM_RANGE_SIZE: {
        return (a->range_size > b->range_size) - (a->range_size < b->range_size);
    }
    case TERM_SPLIT_TEXT: {
        return (a->split_text > b->split_text) - (a->split_text < b->split_text);
    }
    case TERM_REPEATED: {
        int order = (a->repeated.first > b->repeated.first) - (a->repeated.first < b->repeated.first);
        return order ? order : (a->repeated.second > b->repeated.second) - (a->repeated.second < b->repeated.second);
    }
    default:
        return 0;
    }
}
struct values_visit values_visit_clone(struct values_visit x) {
    return x;
}
bool values_visit_equal(struct values_visit a, struct values_visit b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VALUES_VISIT_DONE:
        return estimate_equal(a.done, b.done);
    default:
        return true;
    }
}
int values_visit_compare(struct values_visit a, struct values_visit b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case VALUES_VISIT_DONE: {
        return estimate_compare(a.done, b.done);
    }
    default:
        return 0;
    }
}
struct warnings_cause_list warnings_cause_list_clone(struct warnings_cause_list x) {
    struct warnings_cause_list copy = COPY(x);
    EACH (item, copy) *item = warnings_cause_clone(item);
    return copy;
}
bool warnings_cause_list_equal(struct warnings_cause_list a, struct warnings_cause_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(warnings_cause_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int warnings_cause_list_compare(struct warnings_cause_list a, struct warnings_cause_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = warnings_cause_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct warnings_stop warnings_stop_clone(const struct warnings_stop *x) {
    return *x;
}
bool warnings_stop_equal(const struct warnings_stop *a, const struct warnings_stop *b) {
    return slice_equal(a->sentence, b->sentence) && u64_option_equal(a->rows, b->rows) && u64_option_equal(a->steps, b->steps) && slice_option_equal(a->repeated, b->repeated);
}
int warnings_stop_compare(const struct warnings_stop *a, const struct warnings_stop *b) {
    int order = slice_compare(a->sentence, b->sentence);
    if (!order) order = u64_option_compare(a->rows, b->rows);
    if (!order) order = u64_option_compare(a->steps, b->steps);
    return order ? order : slice_option_compare(a->repeated, b->repeated);
}
struct warnings_stop_option warnings_stop_option_clone(struct warnings_stop_option x) {
    return x;
}
bool warnings_stop_option_equal(struct warnings_stop_option a, struct warnings_stop_option b) {
    return a.some == b.some && (!a.some || warnings_stop_equal(&a.value, &b.value));
}
int warnings_stop_option_compare(struct warnings_stop_option a, struct warnings_stop_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return warnings_stop_compare(&a.value, &b.value);
}
struct warnings_finding warnings_finding_clone(const struct warnings_finding *x) {
    struct warnings_finding copy = *x;
    copy.causes = warnings_cause_list_clone(copy.causes);
    return copy;
}
bool warnings_finding_equal(const struct warnings_finding *a, const struct warnings_finding *b) {
    return lower_error_equal(&a->error, &b->error) && slice_equal(a->site, b->site) && warnings_cause_list_equal(a->causes, b->causes) && warnings_stop_option_equal(a->stop, b->stop);
}
int warnings_finding_compare(const struct warnings_finding *a, const struct warnings_finding *b) {
    int order = lower_error_compare(&a->error, &b->error);
    if (!order) order = slice_compare(a->site, b->site);
    if (!order) order = warnings_cause_list_compare(a->causes, b->causes);
    return order ? order : warnings_stop_option_compare(a->stop, b->stop);
}
struct warnings_cause warnings_cause_clone(const struct warnings_cause *x) {
    struct warnings_cause copy = *x;
    copy.advice = slice_list_clone(copy.advice);
    return copy;
}
bool warnings_cause_equal(const struct warnings_cause *a, const struct warnings_cause *b) {
    return slice_equal(a->input, b->input) && a->editable == b->editable && slice_list_equal(a->advice, b->advice);
}
int warnings_cause_compare(const struct warnings_cause *a, const struct warnings_cause *b) {
    int order = slice_compare(a->input, b->input);
    if (!order) order = (a->editable > b->editable) - (a->editable < b->editable);
    return order ? order : slice_list_compare(a->advice, b->advice);
}
struct termination_input_slice_map termination_input_slice_map_clone(struct termination_input_slice_map x) {
    struct termination_input_slice_map copy = COPY(x);
    return copy;
}
bool termination_input_slice_map_equal(struct termination_input_slice_map a, struct termination_input_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(termination_input_equal(a.at[i].key, b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int termination_input_slice_map_compare(struct termination_input_slice_map a, struct termination_input_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = termination_input_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct warnings_names warnings_names_clone(const struct warnings_names *x) {
    struct warnings_names copy = *x;
    copy.inputs = termination_input_slice_map_clone(copy.inputs);
    copy.causes = size_slice_bool_pair_map_clone(copy.causes);
    return copy;
}
bool warnings_names_equal(const struct warnings_names *a, const struct warnings_names *b) {
    return termination_input_slice_map_equal(a->inputs, b->inputs) && size_slice_bool_pair_map_equal(a->causes, b->causes);
}
int warnings_names_compare(const struct warnings_names *a, const struct warnings_names *b) {
    int order = termination_input_slice_map_compare(a->inputs, b->inputs);
    return order ? order : size_slice_bool_pair_map_compare(a->causes, b->causes);
}
struct theme_entry theme_entry_clone(const struct theme_entry *x) {
    struct theme_entry copy = *x;
    copy.slices = slice_list_clone(copy.slices);
    copy.open = slice_list_clone(copy.open);
    return copy;
}
bool theme_entry_equal(const struct theme_entry *a, const struct theme_entry *b) {
    return a->inherited == b->inherited && slice_equal(a->name, b->name) && slice_option_equal(a->role, b->role) && slice_equal(a->value, b->value) && slice_list_equal(a->slices, b->slices) && slice_list_equal(a->open, b->open) && a->kind == b->kind && syntax_span_equal(a->span, b->span);
}
int theme_entry_compare(const struct theme_entry *a, const struct theme_entry *b) {
    int order = (a->inherited > b->inherited) - (a->inherited < b->inherited);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = slice_option_compare(a->role, b->role);
    if (!order) order = slice_compare(a->value, b->value);
    if (!order) order = slice_list_compare(a->slices, b->slices);
    if (!order) order = slice_list_compare(a->open, b->open);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct theme_origin theme_origin_clone(const struct theme_origin *x) {
    struct theme_origin copy = *x;
    switch (copy.kind) {
    case THEME_ORIGIN_INLINE:
        copy.inline_ = syntax_span_list_clone(copy.inline_);
        break;
    default:
        break;
    }
    return copy;
}
bool theme_origin_equal(const struct theme_origin *a, const struct theme_origin *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case THEME_ORIGIN_FILE:
        return a->file == b->file;
    case THEME_ORIGIN_INLINE:
        return syntax_span_list_equal(a->inline_, b->inline_);
    default:
        return true;
    }
}
int theme_origin_compare(const struct theme_origin *a, const struct theme_origin *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case THEME_ORIGIN_FILE: {
        return (a->file > b->file) - (a->file < b->file);
    }
    case THEME_ORIGIN_INLINE: {
        return syntax_span_list_compare(a->inline_, b->inline_);
    }
    default:
        return 0;
    }
}
struct profiled profiled_clone(const struct profiled *x) {
    return *x;
}
bool profiled_equal(const struct profiled *a, const struct profiled *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->value, b->value);
}
int profiled_compare(const struct profiled *a, const struct profiled *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : slice_compare(a->value, b->value);
}
struct scan_synthetic_list scan_synthetic_list_clone(struct scan_synthetic_list x) {
    struct scan_synthetic_list copy = COPY(x);
    return copy;
}
bool scan_synthetic_list_equal(struct scan_synthetic_list a, struct scan_synthetic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(scan_synthetic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int scan_synthetic_list_compare(struct scan_synthetic_list a, struct scan_synthetic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = scan_synthetic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lowering lowering_clone(const struct lowering *x) {
    struct lowering copy = *x;
    copy.synthetic = scan_synthetic_list_clone(copy.synthetic);
    return copy;
}
bool lowering_equal(const struct lowering *a, const struct lowering *b) {
    return (a->l == b->l || (a->l && b->l && lower_lowerer_equal(a->l, b->l))) && scan_synthetic_list_equal(a->synthetic, b->synthetic) && (a->retention == b->retention || (a->retention && b->retention && retention_equal(a->retention, b->retention)));
}
int lowering_compare(const struct lowering *a, const struct lowering *b) {
    int order = (!a->l || !b->l ? !!a->l - !!b->l : lower_lowerer_compare(a->l, b->l));
    if (!order) order = scan_synthetic_list_compare(a->synthetic, b->synthetic);
    return order ? order : (!a->retention || !b->retention ? !!a->retention - !!b->retention : retention_compare(a->retention, b->retention));
}
struct rows_place_list rows_place_list_clone(struct rows_place_list x) {
    struct rows_place_list copy = COPY(x);
    return copy;
}
bool rows_place_list_equal(struct rows_place_list a, struct rows_place_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rows_place_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int rows_place_list_compare(struct rows_place_list a, struct rows_place_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rows_place_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fonts fonts_clone(const struct fonts *x) {
    struct fonts copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.declared = SHARE(copy.declared);
    return copy;
}
bool fonts_equal(const struct fonts *a, const struct fonts *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && a->children == b->children && (a->declared == b->declared || (a->declared && b->declared && rows_declared_equal(a->declared, b->declared)));
}
int fonts_compare(const struct fonts *a, const struct fonts *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = (a->children > b->children) - (a->children < b->children);
    return order ? order : (!a->declared || !b->declared ? !!a->declared - !!b->declared : rows_declared_compare(a->declared, b->declared));
}
struct fonts_option fonts_option_clone(struct fonts_option x) {
    struct fonts_option copy = x;
    if (copy.some) copy.value = fonts_clone(&copy.value);
    return copy;
}
bool fonts_option_equal(struct fonts_option a, struct fonts_option b) {
    return a.some == b.some && (!a.some || fonts_equal(&a.value, &b.value));
}
int fonts_option_compare(struct fonts_option a, struct fonts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fonts_compare(&a.value, &b.value);
}
struct typing typing_clone(const struct typing *x) {
    struct typing copy = *x;
    copy.scope = SHARE(copy.scope);
    copy.shapes = SHARE(copy.shapes);
    return copy;
}
int typing_compare(const struct typing *a, const struct typing *b) {
    int order = (!a->scope || !b->scope ? !!a->scope - !!b->scope : types_scope_compare(a->scope, b->scope));
    return order ? order : (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
}
struct types_ty_typing_pair types_ty_typing_pair_clone(const struct types_ty_typing_pair *x) {
    struct types_ty_typing_pair copy = *x;
    copy.first = types_ty_clone(&copy.first);
    copy.second = typing_clone(&copy.second);
    return copy;
}
bool types_ty_typing_pair_equal(const struct types_ty_typing_pair *a, const struct types_ty_typing_pair *b) {
    return types_ty_equal(&a->first, &b->first) && typing_equal(&a->second, &b->second);
}
int types_ty_typing_pair_compare(const struct types_ty_typing_pair *a, const struct types_ty_typing_pair *b) {
    int order = types_ty_compare(&a->first, &b->first);
    return order ? order : typing_compare(&a->second, &b->second);
}
struct types_ty_typing_pair_option types_ty_typing_pair_option_clone(struct types_ty_typing_pair_option x) {
    struct types_ty_typing_pair_option copy = x;
    if (copy.some) copy.value = types_ty_typing_pair_clone(&copy.value);
    return copy;
}
bool types_ty_typing_pair_option_equal(struct types_ty_typing_pair_option a, struct types_ty_typing_pair_option b) {
    return a.some == b.some && (!a.some || types_ty_typing_pair_equal(&a.value, &b.value));
}
int types_ty_typing_pair_option_compare(struct types_ty_typing_pair_option a, struct types_ty_typing_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_typing_pair_compare(&a.value, &b.value);
}
struct lower_rows_row lower_rows_row_clone(const struct lower_rows_row *x) {
    struct lower_rows_row copy = *x;
    copy.attr = ast_attr_clone(&copy.attr);
    copy.places = rows_place_list_clone(copy.places);
    copy.fonts = fonts_option_clone(copy.fonts);
    copy.computed = types_ty_typing_pair_option_clone(copy.computed);
    copy.within = SHARE(copy.within);
    return copy;
}
bool lower_rows_row_equal(const struct lower_rows_row *a, const struct lower_rows_row *b) {
    return ast_attr_equal(&a->attr, &b->attr) && rows_place_list_equal(a->places, b->places) && fonts_option_equal(a->fonts, b->fonts) && types_ty_typing_pair_option_equal(a->computed, b->computed) && (a->within == b->within || (a->within && b->within && fonts_list_equal((*a->within), (*b->within))));
}
int lower_rows_row_compare(const struct lower_rows_row *a, const struct lower_rows_row *b) {
    int order = ast_attr_compare(&a->attr, &b->attr);
    if (!order) order = rows_place_list_compare(a->places, b->places);
    if (!order) order = fonts_option_compare(a->fonts, b->fonts);
    if (!order) order = types_ty_typing_pair_option_compare(a->computed, b->computed);
    return order ? order : (!a->within || !b->within ? !!a->within - !!b->within : fonts_list_compare((*a->within), (*b->within)));
}
struct rows_declared rows_declared_clone(const struct rows_declared *x) {
    struct rows_declared copy = *x;
    copy.fonts = slice_declared_font_map_clone(copy.fonts);
    copy.files = slice_slice_u64_i64_option_tuple_list_clone(copy.files);
    return copy;
}
bool rows_declared_equal(const struct rows_declared *a, const struct rows_declared *b) {
    return slice_declared_font_map_equal(a->fonts, b->fonts) && slice_slice_u64_i64_option_tuple_list_equal(a->files, b->files);
}
int rows_declared_compare(const struct rows_declared *a, const struct rows_declared *b) {
    int order = slice_declared_font_map_compare(a->fonts, b->fonts);
    return order ? order : slice_slice_u64_i64_option_tuple_list_compare(a->files, b->files);
}
struct rows_place rows_place_clone(const struct rows_place *x) {
    return *x;
}
bool rows_place_equal(const struct rows_place *a, const struct rows_place *b) {
    return syntax_span_equal(a->row, b->row) && syntax_span_equal(a->at, b->at) && syntax_span_equal(a->literal, b->literal) && a->element == b->element && a->order == b->order && a->index == b->index;
}
int rows_place_compare(const struct rows_place *a, const struct rows_place *b) {
    int order = syntax_span_compare(a->row, b->row);
    if (!order) order = syntax_span_compare(a->at, b->at);
    if (!order) order = syntax_span_compare(a->literal, b->literal);
    if (!order) order = (a->element > b->element) - (a->element < b->element);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    return order ? order : (a->index > b->index) - (a->index < b->index);
}
struct rows_said rows_said_clone(const struct rows_said *x) {
    struct rows_said copy = *x;
    copy.attr = ast_attr_clone(&copy.attr);
    copy.fonts = fonts_option_clone(copy.fonts);
    copy.computed = types_ty_typing_pair_option_clone(copy.computed);
    copy.within = SHARE(copy.within);
    return copy;
}
bool rows_said_equal(const struct rows_said *a, const struct rows_said *b) {
    return ast_attr_equal(&a->attr, &b->attr) && fonts_option_equal(a->fonts, b->fonts) && types_ty_typing_pair_option_equal(a->computed, b->computed) && (a->within == b->within || (a->within && b->within && fonts_list_equal((*a->within), (*b->within)))) && a->element == b->element && a->order == b->order && a->index == b->index;
}
int rows_said_compare(const struct rows_said *a, const struct rows_said *b) {
    int order = ast_attr_compare(&a->attr, &b->attr);
    if (!order) order = fonts_option_compare(a->fonts, b->fonts);
    if (!order) order = types_ty_typing_pair_option_compare(a->computed, b->computed);
    if (!order) order = (!a->within || !b->within ? !!a->within - !!b->within : fonts_list_compare((*a->within), (*b->within)));
    if (!order) order = (a->element > b->element) - (a->element < b->element);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    return order ? order : (a->index > b->index) - (a->index < b->index);
}
struct scan_synthetic scan_synthetic_clone(const struct scan_synthetic *x) {
    return *x;
}
bool scan_synthetic_equal(const struct scan_synthetic *a, const struct scan_synthetic *b) {
    return slice_equal(a->expr, b->expr) && syntax_span_equal(a->span, b->span) && a->strict == b->strict;
}
int scan_synthetic_compare(const struct scan_synthetic *a, const struct scan_synthetic *b) {
    int order = slice_compare(a->expr, b->expr);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : (a->strict > b->strict) - (a->strict < b->strict);
}
struct scan_said scan_said_clone(const struct scan_said *x) {
    struct scan_said copy = *x;
    copy.synthetic = scan_synthetic_list_clone(copy.synthetic);
    copy.words = slice_set_clone(copy.words);
    copy.folded = slice_set_clone(copy.folded);
    return copy;
}
bool scan_said_equal(const struct scan_said *a, const struct scan_said *b) {
    return scan_synthetic_list_equal(a->synthetic, b->synthetic) && a->computed == b->computed && a->computed_measure == b->computed_measure && slice_set_equal(a->words, b->words) && slice_set_equal(a->folded, b->folded);
}
int scan_said_compare(const struct scan_said *a, const struct scan_said *b) {
    int order = scan_synthetic_list_compare(a->synthetic, b->synthetic);
    if (!order) order = (a->computed > b->computed) - (a->computed < b->computed);
    if (!order) order = (a->computed_measure > b->computed_measure) - (a->computed_measure < b->computed_measure);
    if (!order) order = slice_set_compare(a->words, b->words);
    return order ? order : slice_set_compare(a->folded, b->folded);
}
struct typing_option typing_option_clone(struct typing_option x) {
    struct typing_option copy = x;
    if (copy.some) copy.value = typing_clone(&copy.value);
    return copy;
}
bool typing_option_equal(struct typing_option a, struct typing_option b) {
    return a.some == b.some && (!a.some || typing_equal(&a.value, &b.value));
}
int typing_option_compare(struct typing_option a, struct typing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return typing_compare(&a.value, &b.value);
}
struct scan_around scan_around_clone(const struct scan_around *x) {
    struct scan_around copy = *x;
    copy.typing = typing_option_clone(copy.typing);
    copy.within = SHARE(copy.within);
    copy.yielding = SHARE(copy.yielding);
    return copy;
}
bool scan_around_equal(const struct scan_around *a, const struct scan_around *b) {
    return a->svg == b->svg && slice_option_equal(a->parent, b->parent) && typing_option_equal(a->typing, b->typing) && a->left == b->left && (a->within == b->within || (a->within && b->within && fonts_list_equal((*a->within), (*b->within)))) && a->grouped == b->grouped && (a->yielding == b->yielding || (a->yielding && b->yielding && size_list_equal((*a->yielding), (*b->yielding))));
}
int scan_around_compare(const struct scan_around *a, const struct scan_around *b) {
    int order = (a->svg > b->svg) - (a->svg < b->svg);
    if (!order) order = slice_option_compare(a->parent, b->parent);
    if (!order) order = typing_option_compare(a->typing, b->typing);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (!a->within || !b->within ? !!a->within - !!b->within : fonts_list_compare((*a->within), (*b->within)));
    if (!order) order = (a->grouped > b->grouped) - (a->grouped < b->grouped);
    return order ? order : (!a->yielding || !b->yielding ? !!a->yielding - !!b->yielding : size_list_compare((*a->yielding), (*b->yielding)));
}
struct values_bound values_bound_clone(const struct values_bound *x) {
    struct values_bound copy = *x;
    copy.scope = types_scope_clone(&copy.scope);
    copy.checked = SHARE(copy.checked);
    return copy;
}
bool values_bound_equal(const struct values_bound *a, const struct values_bound *b) {
    return slice_equal(a->name, b->name) && (a->value == b->value || (a->value && b->value && expr_equal(a->value, b->value))) && types_scope_equal(&a->scope, &b->scope) && (a->checked == b->checked || (a->checked && b->checked && syntax_span_option_option_equal((*a->checked), (*b->checked))));
}
int values_bound_compare(const struct values_bound *a, const struct values_bound *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (!a->value || !b->value ? !!a->value - !!b->value : expr_compare(a->value, b->value));
    if (!order) order = types_scope_compare(&a->scope, &b->scope);
    return order ? order : (!a->checked || !b->checked ? !!a->checked - !!b->checked : syntax_span_option_option_compare((*a->checked), (*b->checked)));
}
struct prop_syntax prop_syntax_clone(const struct prop_syntax *x) {
    struct prop_syntax copy = *x;
    switch (copy.kind) {
    case PROP_SYNTAX_IMAGE_HINT:
        copy.image_hint = slice_list_clone(copy.image_hint);
        break;
    case PROP_SYNTAX_WORDS:
        copy.words.first = slice_list_clone(copy.words.first);
        break;
    case PROP_SYNTAX_ARIA_WORDS:
        copy.aria_words.second = slice_list_clone(copy.aria_words.second);
        break;
    case PROP_SYNTAX_MEDIA:
        copy.media = media_literal_clone(copy.media);
        break;
    default:
        break;
    }
    return copy;
}
bool prop_syntax_equal(const struct prop_syntax *a, const struct prop_syntax *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROP_SYNTAX_IMAGE_HINT:
        return slice_list_equal(a->image_hint, b->image_hint);
    case PROP_SYNTAX_WORDS:
        return slice_list_equal(a->words.first, b->words.first) && slice_equal(a->words.second, b->words.second);
    case PROP_SYNTAX_ARIA_WORDS:
        return slice_equal(a->aria_words.first, b->aria_words.first) && slice_list_equal(a->aria_words.second, b->aria_words.second);
    case PROP_SYNTAX_MEDIA:
        return media_literal_equal(a->media, b->media);
    default:
        return true;
    }
}
int prop_syntax_compare(const struct prop_syntax *a, const struct prop_syntax *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROP_SYNTAX_IMAGE_HINT: {
        return slice_list_compare(a->image_hint, b->image_hint);
    }
    case PROP_SYNTAX_WORDS: {
        int order = slice_list_compare(a->words.first, b->words.first);
        return order ? order : slice_compare(a->words.second, b->words.second);
    }
    case PROP_SYNTAX_ARIA_WORDS: {
        int order = slice_compare(a->aria_words.first, b->aria_words.first);
        return order ? order : slice_list_compare(a->aria_words.second, b->aria_words.second);
    }
    case PROP_SYNTAX_MEDIA: {
        return media_literal_compare(a->media, b->media);
    }
    default:
        return 0;
    }
}
struct rewritten rewritten_clone(const struct rewritten *x) {
    struct rewritten copy = *x;
    copy.refused = lower_error_list_clone(copy.refused);
    copy.fallbacks = syntax_span_slice_pair_list_clone(copy.fallbacks);
    return copy;
}
bool rewritten_equal(const struct rewritten *a, const struct rewritten *b) {
    return lower_error_list_equal(a->refused, b->refused) && syntax_span_slice_pair_list_equal(a->fallbacks, b->fallbacks);
}
int rewritten_compare(const struct rewritten *a, const struct rewritten *b) {
    int order = lower_error_list_compare(a->refused, b->refused);
    return order ? order : syntax_span_slice_pair_list_compare(a->fallbacks, b->fallbacks);
}
struct file_tokens file_tokens_clone(const struct file_tokens *x) {
    struct file_tokens copy = *x;
    copy.tokens = var_tokens_tokens_option_clone(copy.tokens);
    copy.own = syntax_span_set_option_clone(copy.own);
    copy.carried_rows = ast_attr_list_clone(copy.carried_rows);
    return copy;
}
bool file_tokens_equal(const struct file_tokens *a, const struct file_tokens *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && var_tokens_tokens_option_equal(a->tokens, b->tokens) && syntax_span_set_option_equal(a->own, b->own) && ast_attr_list_equal(a->carried_rows, b->carried_rows);
}
int file_tokens_compare(const struct file_tokens *a, const struct file_tokens *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = var_tokens_tokens_option_compare(a->tokens, b->tokens);
    if (!order) order = syntax_span_set_option_compare(a->own, b->own);
    return order ? order : ast_attr_list_compare(a->carried_rows, b->carried_rows);
}
struct var_tokens_why var_tokens_why_clone(const struct var_tokens_why *x) {
    return *x;
}
bool var_tokens_why_equal(const struct var_tokens_why *a, const struct var_tokens_why *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VAR_TOKENS_WHY_UNKNOWN:
        return slice_equal(a->unknown.first, b->unknown.first) && a->unknown.second == b->unknown.second;
    default:
        return true;
    }
}
int var_tokens_why_compare(const struct var_tokens_why *a, const struct var_tokens_why *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VAR_TOKENS_WHY_UNKNOWN: {
        int order = slice_compare(a->unknown.first, b->unknown.first);
        return order ? order : (a->unknown.second > b->unknown.second) - (a->unknown.second < b->unknown.second);
    }
    default:
        return 0;
    }
}
struct var_tokens_found var_tokens_found_clone(const struct var_tokens_found *x) {
    return *x;
}
bool var_tokens_found_equal(const struct var_tokens_found *a, const struct var_tokens_found *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VAR_TOKENS_FOUND_CALL:
        return size_range_equal(a->call.at, b->call.at) && slice_equal(a->call.name, b->call.name) && slice_option_equal(a->call.fallback, b->call.fallback);
    case VAR_TOKENS_FOUND_BAD:
        return var_tokens_why_equal(&a->bad, &b->bad);
    default:
        return true;
    }
}
int var_tokens_found_compare(const struct var_tokens_found *a, const struct var_tokens_found *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VAR_TOKENS_FOUND_CALL: {
        int order = size_range_compare(a->call.at, b->call.at);
        if (!order) order = slice_compare(a->call.name, b->call.name);
        return order ? order : slice_option_compare(a->call.fallback, b->call.fallback);
    }
    case VAR_TOKENS_FOUND_BAD: {
        return var_tokens_why_compare(&a->bad, &b->bad);
    }
    default:
        return 0;
    }
}
struct bindings_name bindings_name_clone(const struct bindings_name *x) {
    return *x;
}
bool bindings_name_equal(const struct bindings_name *a, const struct bindings_name *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BINDINGS_NAME_LOCAL:
        return a->local.first == b->local.first && slice_equal(a->local.second, b->local.second);
    case BINDINGS_NAME_FUNCTION:
        return slice_equal(a->function, b->function);
    default:
        return true;
    }
}
int bindings_name_compare(const struct bindings_name *a, const struct bindings_name *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BINDINGS_NAME_LOCAL: {
        int order = (a->local.first > b->local.first) - (a->local.first < b->local.first);
        return order ? order : slice_compare(a->local.second, b->local.second);
    }
    case BINDINGS_NAME_FUNCTION: {
        return slice_compare(a->function, b->function);
    }
    default:
        return 0;
    }
}
struct bindings_name_bindings_name_set_map bindings_name_bindings_name_set_map_clone(struct bindings_name_bindings_name_set_map x) {
    struct bindings_name_bindings_name_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = bindings_name_set_clone(item->value);
    }
    return copy;
}
bool bindings_name_bindings_name_set_map_equal(struct bindings_name_bindings_name_set_map a, struct bindings_name_bindings_name_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i].key, &b.at[i].key) && bindings_name_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int bindings_name_bindings_name_set_map_compare(struct bindings_name_bindings_name_set_map a, struct bindings_name_bindings_name_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = bindings_name_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_bindings_name_list_map bindings_name_bindings_name_list_map_clone(struct bindings_name_bindings_name_list_map x) {
    struct bindings_name_bindings_name_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = bindings_name_list_clone(item->value);
    }
    return copy;
}
bool bindings_name_bindings_name_list_map_equal(struct bindings_name_bindings_name_list_map a, struct bindings_name_bindings_name_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i].key, &b.at[i].key) && bindings_name_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int bindings_name_bindings_name_list_map_compare(struct bindings_name_bindings_name_list_map a, struct bindings_name_bindings_name_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = bindings_name_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_set bindings_name_set_clone(struct bindings_name_set x) {
    struct bindings_name_set copy = COPY(x);
    return copy;
}
bool bindings_name_set_equal(struct bindings_name_set a, struct bindings_name_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bindings_name_set_compare(struct bindings_name_set a, struct bindings_name_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_ast_attr_map bindings_name_ast_attr_map_clone(struct bindings_name_ast_attr_map x) {
    struct bindings_name_ast_attr_map copy = COPY(x);
    EACH (item, copy) {
        item->value = ast_attr_clone(&item->value);
    }
    return copy;
}
bool bindings_name_ast_attr_map_equal(struct bindings_name_ast_attr_map a, struct bindings_name_ast_attr_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i].key, &b.at[i].key) && ast_attr_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int bindings_name_ast_attr_map_compare(struct bindings_name_ast_attr_map a, struct bindings_name_ast_attr_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = ast_attr_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_slice_map bindings_name_slice_map_clone(struct bindings_name_slice_map x) {
    struct bindings_name_slice_map copy = COPY(x);
    return copy;
}
bool bindings_name_slice_map_equal(struct bindings_name_slice_map a, struct bindings_name_slice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i].key, &b.at[i].key) && slice_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int bindings_name_slice_map_compare(struct bindings_name_slice_map a, struct bindings_name_slice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scoped scoped_clone(const struct scoped *x) {
    struct scoped copy = *x;
    copy.components = slice_size_map_clone(copy.components);
    copy.declared = slice_set_clone(copy.declared);
    copy.read = slice_set_clone(copy.read);
    return copy;
}
bool scoped_equal(const struct scoped *a, const struct scoped *b) {
    return slice_size_map_equal(a->components, b->components) && slice_set_equal(a->declared, b->declared) && slice_set_equal(a->read, b->read);
}
int scoped_compare(const struct scoped *a, const struct scoped *b) {
    int order = slice_size_map_compare(a->components, b->components);
    if (!order) order = slice_set_compare(a->declared, b->declared);
    return order ? order : slice_set_compare(a->read, b->read);
}
struct scoped_option scoped_option_clone(struct scoped_option x) {
    struct scoped_option copy = x;
    if (copy.some) copy.value = scoped_clone(&copy.value);
    return copy;
}
bool scoped_option_equal(struct scoped_option a, struct scoped_option b) {
    return a.some == b.some && (!a.some || scoped_equal(&a.value, &b.value));
}
int scoped_option_compare(struct scoped_option a, struct scoped_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scoped_compare(&a.value, &b.value);
}
struct bindings_reads bindings_reads_clone(const struct bindings_reads *x) {
    struct bindings_reads copy = *x;
    copy.dependencies = bindings_name_bindings_name_set_map_clone(copy.dependencies);
    copy.users = bindings_name_bindings_name_list_map_clone(copy.users);
    copy.plain = bindings_name_set_clone(copy.plain);
    copy.style = bindings_name_ast_attr_map_clone(copy.style);
    copy.variables = bindings_name_slice_map_clone(copy.variables);
    copy.scoped = scoped_option_clone(copy.scoped);
    return copy;
}
bool bindings_reads_equal(const struct bindings_reads *a, const struct bindings_reads *b) {
    return bindings_name_bindings_name_set_map_equal(a->dependencies, b->dependencies) && bindings_name_bindings_name_list_map_equal(a->users, b->users) && bindings_name_set_equal(a->plain, b->plain) && bindings_name_ast_attr_map_equal(a->style, b->style) && bindings_name_slice_map_equal(a->variables, b->variables) && scoped_option_equal(a->scoped, b->scoped);
}
int bindings_reads_compare(const struct bindings_reads *a, const struct bindings_reads *b) {
    int order = bindings_name_bindings_name_set_map_compare(a->dependencies, b->dependencies);
    if (!order) order = bindings_name_bindings_name_list_map_compare(a->users, b->users);
    if (!order) order = bindings_name_set_compare(a->plain, b->plain);
    if (!order) order = bindings_name_ast_attr_map_compare(a->style, b->style);
    if (!order) order = bindings_name_slice_map_compare(a->variables, b->variables);
    return order ? order : scoped_option_compare(a->scoped, b->scoped);
}
struct scoped_property scoped_property_clone(const struct scoped_property *x) {
    struct scoped_property copy = *x;
    switch (copy.kind) {
    case SCOPED_PROPERTY_BOUND:
        copy.bound.first = expr_clone(&copy.bound.first);
        copy.bound.second = types_ty_clone(&copy.bound.second);
        break;
    case SCOPED_PROPERTY_PENDING:
        copy.pending = SHARE(copy.pending);
        break;
    case SCOPED_PROPERTY_SHARED:
        copy.shared.second = types_ty_clone(&copy.shared.second);
        break;
    default:
        break;
    }
    return copy;
}
bool scoped_property_equal(const struct scoped_property *a, const struct scoped_property *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCOPED_PROPERTY_BOUND:
        return expr_equal(&a->bound.first, &b->bound.first) && types_ty_equal(&a->bound.second, &b->bound.second);
    case SCOPED_PROPERTY_PENDING:
        return (a->pending == b->pending || (a->pending && b->pending && scoped_pending_equal(a->pending, b->pending)));
    case SCOPED_PROPERTY_SHARED:
        return a->shared.first == b->shared.first && types_ty_equal(&a->shared.second, &b->shared.second) && syntax_span_equal(a->shared.third, b->shared.third);
    default:
        return true;
    }
}
int scoped_property_compare(const struct scoped_property *a, const struct scoped_property *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCOPED_PROPERTY_BOUND: {
        int order = expr_compare(&a->bound.first, &b->bound.first);
        return order ? order : types_ty_compare(&a->bound.second, &b->bound.second);
    }
    case SCOPED_PROPERTY_PENDING: {
        return (!a->pending || !b->pending ? !!a->pending - !!b->pending : scoped_pending_compare(a->pending, b->pending));
    }
    case SCOPED_PROPERTY_SHARED: {
        int order = (a->shared.first > b->shared.first) - (a->shared.first < b->shared.first);
        if (!order) order = types_ty_compare(&a->shared.second, &b->shared.second);
        return order ? order : syntax_span_compare(a->shared.third, b->shared.third);
    }
    default:
        return 0;
    }
}
struct scoped_pending scoped_pending_clone(const struct scoped_pending *x) {
    struct scoped_pending copy = *x;
    copy.value = expr_clone(&copy.value);
    copy.scope = types_scope_clone(&copy.scope);
    return copy;
}
bool scoped_pending_equal(const struct scoped_pending *a, const struct scoped_pending *b) {
    return expr_equal(&a->value, &b->value) && types_scope_equal(&a->scope, &b->scope) && u32_option_equal(a->arm, b->arm) && a->instance == b->instance && a->locals == b->locals;
}
int scoped_pending_compare(const struct scoped_pending *a, const struct scoped_pending *b) {
    int order = expr_compare(&a->value, &b->value);
    if (!order) order = types_scope_compare(&a->scope, &b->scope);
    if (!order) order = u32_option_compare(a->arm, b->arm);
    if (!order) order = (a->instance > b->instance) - (a->instance < b->instance);
    return order ? order : (a->locals > b->locals) - (a->locals < b->locals);
}
struct scoped_resolver scoped_resolver_clone(const struct scoped_resolver *x) {
    struct scoped_resolver copy = *x;
    copy.names = slice_ref_types_ty_triple_list_clone(copy.names);
    copy.active = size_slice_pair_list_clone(copy.active);
    return copy;
}
bool scoped_resolver_equal(const struct scoped_resolver *a, const struct scoped_resolver *b) {
    return (a->lower == b->lower || (a->lower && b->lower && lower_lowerer_equal(a->lower, b->lower))) && slice_ref_types_ty_triple_list_equal(a->names, b->names) && size_slice_pair_list_equal(a->active, b->active) && a->budget == b->budget && a->as_text == b->as_text;
}
int scoped_resolver_compare(const struct scoped_resolver *a, const struct scoped_resolver *b) {
    int order = (!a->lower || !b->lower ? !!a->lower - !!b->lower : lower_lowerer_compare(a->lower, b->lower));
    if (!order) order = slice_ref_types_ty_triple_list_compare(a->names, b->names);
    if (!order) order = size_slice_pair_list_compare(a->active, b->active);
    if (!order) order = (a->budget > b->budget) - (a->budget < b->budget);
    return order ? order : (a->as_text > b->as_text) - (a->as_text < b->as_text);
}
struct visible_keys_reader visible_keys_reader_clone(const struct visible_keys_reader *x) {
    return *x;
}
bool visible_keys_reader_equal(const struct visible_keys_reader *a, const struct visible_keys_reader *b) {
    return slice_equal(a->target, b->target) && slice_equal(a->kind, b->kind) && syntax_span_equal(a->span, b->span);
}
int visible_keys_reader_compare(const struct visible_keys_reader *a, const struct visible_keys_reader *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->kind, b->kind);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct style_host style_host_clone(const struct style_host *x) {
    return *x;
}
bool style_host_equal(const struct style_host *a, const struct style_host *b) {
    return slice_equal(a->host, b->host) && slice_option_equal(a->on, b->on) && a->none == b->none && slice_equal(a->why, b->why);
}
int style_host_compare(const struct style_host *a, const struct style_host *b) {
    int order = slice_compare(a->host, b->host);
    if (!order) order = slice_option_compare(a->on, b->on);
    if (!order) order = (a->none > b->none) - (a->none < b->none);
    return order ? order : slice_compare(a->why, b->why);
}
struct warnings_tokens warnings_tokens_clone(const struct warnings_tokens *x) {
    struct warnings_tokens copy = *x;
    copy.one = slice_slice_bool_triple_list_clone(copy.one);
    return copy;
}
bool warnings_tokens_equal(const struct warnings_tokens *a, const struct warnings_tokens *b) {
    return slice_slice_bool_triple_list_equal(a->one, b->one) && a->design == b->design;
}
int warnings_tokens_compare(const struct warnings_tokens *a, const struct warnings_tokens *b) {
    int order = slice_slice_bool_triple_list_compare(a->one, b->one);
    return order ? order : (a->design > b->design) - (a->design < b->design);
}
struct leaves leaves_clone(const struct leaves *x) {
    struct leaves copy = *x;
    copy.fns = fn_decl_list_clone(copy.fns);
    copy.derives = ast_binding_list_clone(copy.derives);
    copy.theme = slice_slice_pair_list_clone(copy.theme);
    copy.named = slice_list_clone(copy.named);
    return copy;
}
bool leaves_equal(const struct leaves *a, const struct leaves *b) {
    return fn_decl_list_equal(a->fns, b->fns) && ast_binding_list_equal(a->derives, b->derives) && slice_slice_pair_list_equal(a->theme, b->theme) && slice_list_equal(a->named, b->named);
}
int leaves_compare(const struct leaves *a, const struct leaves *b) {
    int order = fn_decl_list_compare(a->fns, b->fns);
    if (!order) order = ast_binding_list_compare(a->derives, b->derives);
    if (!order) order = slice_slice_pair_list_compare(a->theme, b->theme);
    return order ? order : slice_list_compare(a->named, b->named);
}
struct warnings_site warnings_site_clone(const struct warnings_site *x) {
    struct warnings_site copy = *x;
    copy.colours = slice_list_clone(copy.colours);
    return copy;
}
bool warnings_site_equal(const struct warnings_site *a, const struct warnings_site *b) {
    return syntax_span_equal(a->span, b->span) && slice_equal(a->name, b->name) && a->paints == b->paints && slice_list_equal(a->colours, b->colours) && a->token == b->token;
}
int warnings_site_compare(const struct warnings_site *a, const struct warnings_site *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = (a->paints > b->paints) - (a->paints < b->paints);
    if (!order) order = slice_list_compare(a->colours, b->colours);
    return order ? order : (a->token > b->token) - (a->token < b->token);
}
struct clock clock_clone(const struct clock *x) {
    struct clock copy = *x;
    copy.fns = fn_decl_list_clone(copy.fns);
    copy.names = slice_u8_map_clone(copy.names);
    return copy;
}
bool clock_equal(const struct clock *a, const struct clock *b) {
    return fn_decl_list_equal(a->fns, b->fns) && slice_u8_map_equal(a->names, b->names);
}
int clock_compare(const struct clock *a, const struct clock *b) {
    int order = fn_decl_list_compare(a->fns, b->fns);
    return order ? order : slice_u8_map_compare(a->names, b->names);
}
struct clock_call clock_call_clone(const struct clock_call *x) {
    struct clock_call copy = *x;
    copy.args = expr_list_clone(copy.args);
    copy.scope = slice_ast_node_ref_pair_list_clone(copy.scope);
    return copy;
}
bool clock_call_equal(const struct clock_call *a, const struct clock_call *b) {
    return expr_list_equal(a->args, b->args) && slice_ast_node_ref_pair_list_equal(a->scope, b->scope);
}
int clock_call_compare(const struct clock_call *a, const struct clock_call *b) {
    int order = expr_list_compare(a->args, b->args);
    return order ? order : slice_ast_node_ref_pair_list_compare(a->scope, b->scope);
}
struct counts counts_clone(const struct counts *x) {
    struct counts copy = *x;
    copy.seen = u32_u32_u32_u32_tuple_set_clone(copy.seen);
    copy.past = expr_list_clone(copy.past);
    copy.out = lower_error_list_clone(copy.out);
    return copy;
}
bool counts_equal(const struct counts *a, const struct counts *b) {
    return (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && u32_u32_u32_u32_tuple_set_equal(a->seen, b->seen) && expr_list_equal(a->past, b->past) && lower_error_list_equal(a->out, b->out);
}
int counts_compare(const struct counts *a, const struct counts *b) {
    int order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = u32_u32_u32_u32_tuple_set_compare(a->seen, b->seen);
    if (!order) order = expr_list_compare(a->past, b->past);
    return order ? order : lower_error_list_compare(a->out, b->out);
}
struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_clone(struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map x) {
    struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = lower_error_u32_slice_call_pair_shared_pair_set_pair_clone(&item->value);
    }
    return copy;
}
bool syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_equal(struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map a, struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && lower_error_u32_slice_call_pair_shared_pair_set_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_compare(struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map a, struct syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = lower_error_u32_slice_call_pair_shared_pair_set_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_clone(struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map x) {
    struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map copy = COPY(x);
    EACH (item, copy) {
        item->key = SHARE(item->key);
        item->value = syntax_span_u32_slice_call_pair_shared_pair_pair_set_clone(item->value);
    }
    return copy;
}
bool slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_equal(struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map a, struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i].key == b.at[i].key || (a.at[i].key && b.at[i].key && slice_call_pair_equal(a.at[i].key, b.at[i].key))) && syntax_span_u32_slice_call_pair_shared_pair_pair_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_compare(struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map a, struct slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i].key || !b.at[i].key ? !!a.at[i].key - !!b.at[i].key : slice_call_pair_compare(a.at[i].key, b.at[i].key));
        if (!order) order = syntax_span_u32_slice_call_pair_shared_pair_pair_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct described_described described_described_clone(const struct described_described *x) {
    struct described_described copy = *x;
    copy.found = syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_clone(copy.found);
    copy.calls = slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_clone(copy.calls);
    return copy;
}
bool described_described_equal(const struct described_described *a, const struct described_described *b) {
    return syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_equal(a->found, b->found) && slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_equal(a->calls, b->calls);
}
int described_described_compare(const struct described_described *a, const struct described_described *b) {
    int order = syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_compare(a->found, b->found);
    return order ? order : slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_compare(a->calls, b->calls);
}
struct geometry_ids geometry_ids_clone(const struct geometry_ids *x) {
    struct geometry_ids copy = *x;
    copy.ids = slice_set_clone(copy.ids);
    copy.computed = slice_slice_pair_list_clone(copy.computed);
    copy.test_ids = slice_set_clone(copy.test_ids);
    return copy;
}
bool geometry_ids_equal(const struct geometry_ids *a, const struct geometry_ids *b) {
    return slice_set_equal(a->ids, b->ids) && slice_slice_pair_list_equal(a->computed, b->computed) && slice_set_equal(a->test_ids, b->test_ids);
}
int geometry_ids_compare(const struct geometry_ids *a, const struct geometry_ids *b) {
    int order = slice_set_compare(a->ids, b->ids);
    if (!order) order = slice_slice_pair_list_compare(a->computed, b->computed);
    return order ? order : slice_set_compare(a->test_ids, b->test_ids);
}
struct header_bar_bar header_bar_bar_clone(const struct header_bar_bar *x) {
    struct header_bar_bar copy = *x;
    copy.unplaced = syntax_span_slice_pair_list_clone(copy.unplaced);
    copy.unspoken = ast_attr_ref_list_clone(copy.unspoken);
    return copy;
}
bool header_bar_bar_equal(const struct header_bar_bar *a, const struct header_bar_bar *b) {
    return a->headings == b->headings && (a->title == b->title || (a->title && b->title && ast_node_equal(a->title, b->title))) && a->doubt == b->doubt && a->passed == b->passed && a->subtitle == b->subtitle && a->avatar == b->avatar && a->search == b->search && a->tablist == b->tablist && a->tap == b->tap && a->placed == b->placed && syntax_span_slice_pair_list_equal(a->unplaced, b->unplaced) && ast_attr_ref_list_equal(a->unspoken, b->unspoken);
}
int header_bar_bar_compare(const struct header_bar_bar *a, const struct header_bar_bar *b) {
    int order = (a->headings > b->headings) - (a->headings < b->headings);
    if (!order) order = (!a->title || !b->title ? !!a->title - !!b->title : ast_node_compare(a->title, b->title));
    if (!order) order = (a->doubt > b->doubt) - (a->doubt < b->doubt);
    if (!order) order = (a->passed > b->passed) - (a->passed < b->passed);
    if (!order) order = (a->subtitle > b->subtitle) - (a->subtitle < b->subtitle);
    if (!order) order = (a->avatar > b->avatar) - (a->avatar < b->avatar);
    if (!order) order = (a->search > b->search) - (a->search < b->search);
    if (!order) order = (a->tablist > b->tablist) - (a->tablist < b->tablist);
    if (!order) order = (a->tap > b->tap) - (a->tap < b->tap);
    if (!order) order = (a->placed > b->placed) - (a->placed < b->placed);
    if (!order) order = syntax_span_slice_pair_list_compare(a->unplaced, b->unplaced);
    return order ? order : ast_attr_ref_list_compare(a->unspoken, b->unspoken);
}
struct launch_names launch_names_clone(const struct launch_names *x) {
    struct launch_names copy = *x;
    copy.fns = fn_decl_list_clone(copy.fns);
    copy.clocks = slice_set_clone(copy.clocks);
    copy.launch = slice_set_clone(copy.launch);
    copy.zero = slice_set_clone(copy.zero);
    return copy;
}
bool launch_names_equal(const struct launch_names *a, const struct launch_names *b) {
    return fn_decl_list_equal(a->fns, b->fns) && slice_set_equal(a->clocks, b->clocks) && slice_set_equal(a->launch, b->launch) && slice_set_equal(a->zero, b->zero);
}
int launch_names_compare(const struct launch_names *a, const struct launch_names *b) {
    int order = fn_decl_list_compare(a->fns, b->fns);
    if (!order) order = slice_set_compare(a->clocks, b->clocks);
    if (!order) order = slice_set_compare(a->launch, b->launch);
    return order ? order : slice_set_compare(a->zero, b->zero);
}
struct miswiring_piece miswiring_piece_clone(const struct miswiring_piece *x) {
    return *x;
}
bool miswiring_piece_equal(const struct miswiring_piece *a, const struct miswiring_piece *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MISWIRING_PIECE_TEXT:
        return slice_equal(a->text, b->text);
    case MISWIRING_PIECE_HOLE:
        return slice_equal(a->hole, b->hole);
    default:
        return true;
    }
}
int miswiring_piece_compare(const struct miswiring_piece *a, const struct miswiring_piece *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MISWIRING_PIECE_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case MISWIRING_PIECE_HOLE: {
        return slice_compare(a->hole, b->hole);
    }
    default:
        return 0;
    }
}
struct miswiring_piece_list miswiring_piece_list_clone(struct miswiring_piece_list x) {
    struct miswiring_piece_list copy = COPY(x);
    return copy;
}
bool miswiring_piece_list_equal(struct miswiring_piece_list a, struct miswiring_piece_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(miswiring_piece_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int miswiring_piece_list_compare(struct miswiring_piece_list a, struct miswiring_piece_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = miswiring_piece_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct miswiring_name miswiring_name_clone(const struct miswiring_name *x) {
    struct miswiring_name copy = *x;
    copy.value = miswiring_piece_list_clone(copy.value);
    return copy;
}
bool miswiring_name_equal(const struct miswiring_name *a, const struct miswiring_name *b) {
    return miswiring_piece_list_equal(a->value, b->value);
}
int miswiring_name_compare(const struct miswiring_name *a, const struct miswiring_name *b) {
    return miswiring_piece_list_compare(a->value, b->value);
}
struct miswiring_key miswiring_key_clone(const struct miswiring_key *x) {
    return *x;
}
bool miswiring_key_equal(const struct miswiring_key *a, const struct miswiring_key *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MISWIRING_KEY_LITERAL:
        return slice_equal(a->literal, b->literal);
    case MISWIRING_KEY_ENTRY_ID:
        return slice_equal(a->entry_id, b->entry_id);
    default:
        return true;
    }
}
int miswiring_key_compare(const struct miswiring_key *a, const struct miswiring_key *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MISWIRING_KEY_LITERAL: {
        return slice_compare(a->literal, b->literal);
    }
    case MISWIRING_KEY_ENTRY_ID: {
        return slice_compare(a->entry_id, b->entry_id);
    }
    default:
        return 0;
    }
}
struct names_unnamed_option names_unnamed_option_clone(struct names_unnamed_option x) {
    return x;
}
bool names_unnamed_option_equal(struct names_unnamed_option a, struct names_unnamed_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int names_unnamed_option_compare(struct names_unnamed_option a, struct names_unnamed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct call call_clone(const struct call *x) {
    struct call copy = *x;
    copy.blank = slice_set_clone(copy.blank);
    return copy;
}
bool call_equal(const struct call *a, const struct call *b) {
    return slice_set_equal(a->blank, b->blank) && names_unnamed_option_equal(a->fill, b->fill) && a->labelled == b->labelled && a->hidden == b->hidden && a->control == b->control;
}
int call_compare(const struct call *a, const struct call *b) {
    int order = slice_set_compare(a->blank, b->blank);
    if (!order) order = names_unnamed_option_compare(a->fill, b->fill);
    if (!order) order = (a->labelled > b->labelled) - (a->labelled < b->labelled);
    if (!order) order = (a->hidden > b->hidden) - (a->hidden < b->hidden);
    return order ? order : (a->control > b->control) - (a->control < b->control);
}
struct slice_call_pair_names_unnamed_option_map slice_call_pair_names_unnamed_option_map_clone(struct slice_call_pair_names_unnamed_option_map x) {
    struct slice_call_pair_names_unnamed_option_map copy = COPY(x);
    EACH (item, copy) {
        item->key = slice_call_pair_clone(&item->key);
    }
    return copy;
}
bool slice_call_pair_names_unnamed_option_map_equal(struct slice_call_pair_names_unnamed_option_map a, struct slice_call_pair_names_unnamed_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_call_pair_equal(&a.at[i].key, &b.at[i].key) && names_unnamed_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_call_pair_names_unnamed_option_map_compare(struct slice_call_pair_names_unnamed_option_map a, struct slice_call_pair_names_unnamed_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_call_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = names_unnamed_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_ref_call_pair_names_unnamed_option_map ast_node_ref_call_pair_names_unnamed_option_map_clone(struct ast_node_ref_call_pair_names_unnamed_option_map x) {
    struct ast_node_ref_call_pair_names_unnamed_option_map copy = COPY(x);
    EACH (item, copy) {
        item->key = ast_node_ref_call_pair_clone(&item->key);
    }
    return copy;
}
bool ast_node_ref_call_pair_names_unnamed_option_map_equal(struct ast_node_ref_call_pair_names_unnamed_option_map a, struct ast_node_ref_call_pair_names_unnamed_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_ref_call_pair_equal(&a.at[i].key, &b.at[i].key) && names_unnamed_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int ast_node_ref_call_pair_names_unnamed_option_map_compare(struct ast_node_ref_call_pair_names_unnamed_option_map a, struct ast_node_ref_call_pair_names_unnamed_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_ref_call_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = names_unnamed_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_call_pair_shared_set slice_call_pair_shared_set_clone(struct slice_call_pair_shared_set x) {
    struct slice_call_pair_shared_set copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool slice_call_pair_shared_set_equal(struct slice_call_pair_shared_set a, struct slice_call_pair_shared_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && slice_call_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int slice_call_pair_shared_set_compare(struct slice_call_pair_shared_set a, struct slice_call_pair_shared_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : slice_call_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct names_names names_names_clone(const struct names_names *x) {
    struct names_names copy = *x;
    copy.components = slice_ast_component_ref_map_clone(copy.components);
    copy.drawing = slice_set_clone(copy.drawing);
    copy.contents = slice_call_pair_names_unnamed_option_map_clone(copy.contents);
    copy.fills = ast_node_ref_call_pair_names_unnamed_option_map_clone(copy.fills);
    copy.walked = slice_call_pair_shared_set_clone(copy.walked);
    copy.seen = syntax_span_set_clone(copy.seen);
    copy.out = lower_error_list_clone(copy.out);
    copy.described = described_described_clone(&copy.described);
    copy.covering = slice_bool_bool_pair_map_clone(copy.covering);
    return copy;
}
bool names_names_equal(const struct names_names *a, const struct names_names *b) {
    return (a->expanded == b->expanded || (a->expanded && b->expanded && expanded_equal(a->expanded, b->expanded))) && slice_ast_component_ref_map_equal(a->components, b->components) && slice_set_equal(a->drawing, b->drawing) && slice_call_pair_names_unnamed_option_map_equal(a->contents, b->contents) && ast_node_ref_call_pair_names_unnamed_option_map_equal(a->fills, b->fills) && slice_call_pair_shared_set_equal(a->walked, b->walked) && syntax_span_set_equal(a->seen, b->seen) && lower_error_list_equal(a->out, b->out) && described_described_equal(&a->described, &b->described) && slice_bool_bool_pair_map_equal(a->covering, b->covering);
}
int names_names_compare(const struct names_names *a, const struct names_names *b) {
    int order = (!a->expanded || !b->expanded ? !!a->expanded - !!b->expanded : expanded_compare(a->expanded, b->expanded));
    if (!order) order = slice_ast_component_ref_map_compare(a->components, b->components);
    if (!order) order = slice_set_compare(a->drawing, b->drawing);
    if (!order) order = slice_call_pair_names_unnamed_option_map_compare(a->contents, b->contents);
    if (!order) order = ast_node_ref_call_pair_names_unnamed_option_map_compare(a->fills, b->fills);
    if (!order) order = slice_call_pair_shared_set_compare(a->walked, b->walked);
    if (!order) order = syntax_span_set_compare(a->seen, b->seen);
    if (!order) order = lower_error_list_compare(a->out, b->out);
    if (!order) order = described_described_compare(&a->described, &b->described);
    return order ? order : slice_bool_bool_pair_map_compare(a->covering, b->covering);
}
struct own_list_own own_list_own_clone(const struct own_list_own *x) {
    struct own_list_own copy = *x;
    copy.fns = fn_decl_list_clone(copy.fns);
    copy.walked = size_size_pair_size_list_map_clone(copy.walked);
    copy.declared = slice_set_clone(copy.declared);
    copy.seen = syntax_span_set_clone(copy.seen);
    copy.out = lower_error_list_clone(copy.out);
    return copy;
}
bool own_list_own_equal(const struct own_list_own *a, const struct own_list_own *b) {
    return fn_decl_list_equal(a->fns, b->fns) && size_size_pair_size_list_map_equal(a->walked, b->walked) && (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && slice_set_equal(a->declared, b->declared) && syntax_span_set_equal(a->seen, b->seen) && lower_error_list_equal(a->out, b->out);
}
int own_list_own_compare(const struct own_list_own *a, const struct own_list_own *b) {
    int order = fn_decl_list_compare(a->fns, b->fns);
    if (!order) order = size_size_pair_size_list_map_compare(a->walked, b->walked);
    if (!order) order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = slice_set_compare(a->declared, b->declared);
    if (!order) order = syntax_span_set_compare(a->seen, b->seen);
    return order ? order : lower_error_list_compare(a->out, b->out);
}
struct plain_field_around plain_field_around_clone(struct plain_field_around x) {
    return x;
}
bool plain_field_around_equal(struct plain_field_around a, struct plain_field_around b) {
    return a.root == b.root && a.row == b.row && a.boxed == b.boxed;
}
int plain_field_around_compare(struct plain_field_around a, struct plain_field_around b) {
    int order = (a.root > b.root) - (a.root < b.root);
    if (!order) order = (a.row > b.row) - (a.row < b.row);
    return order ? order : (a.boxed > b.boxed) - (a.boxed < b.boxed);
}
struct required_header_check required_header_check_clone(const struct required_header_check *x) {
    struct required_header_check copy = *x;
    copy.styles = style_decl_list_clone(copy.styles);
    copy.out = lower_error_list_clone(copy.out);
    return copy;
}
bool required_header_check_equal(const struct required_header_check *a, const struct required_header_check *b) {
    return style_decl_list_equal(a->styles, b->styles) && a->routed == b->routed && lower_error_list_equal(a->out, b->out);
}
int required_header_check_compare(const struct required_header_check *a, const struct required_header_check *b) {
    int order = style_decl_list_compare(a->styles, b->styles);
    if (!order) order = (a->routed > b->routed) - (a->routed < b->routed);
    return order ? order : lower_error_list_compare(a->out, b->out);
}
struct controlled controlled_clone(const struct controlled *x) {
    struct controlled copy = *x;
    copy.ids = syntax_span_slice_pair_set_clone(copy.ids);
    copy.exprs = syntax_span_expr_pair_list_clone(copy.exprs);
    return copy;
}
bool controlled_equal(const struct controlled *a, const struct controlled *b) {
    return syntax_span_slice_pair_set_equal(a->ids, b->ids) && syntax_span_expr_pair_list_equal(a->exprs, b->exprs);
}
int controlled_compare(const struct controlled *a, const struct controlled *b) {
    int order = syntax_span_slice_pair_set_compare(a->ids, b->ids);
    return order ? order : syntax_span_expr_pair_list_compare(a->exprs, b->exprs);
}
struct root_replace_app root_replace_app_clone(const struct root_replace_app *x) {
    struct root_replace_app copy = *x;
    copy.actions = slice_ast_action_ref_map_clone(copy.actions);
    return copy;
}
bool root_replace_app_equal(const struct root_replace_app *a, const struct root_replace_app *b) {
    return (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && slice_ast_action_ref_map_equal(a->actions, b->actions) && slice_equal(a->slot, b->slot) && (a->table == b->table || (a->table && b->table && route_table_equal(a->table, b->table))) && slice_equal(a->launched, b->launched);
}
int root_replace_app_compare(const struct root_replace_app *a, const struct root_replace_app *b) {
    int order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = slice_ast_action_ref_map_compare(a->actions, b->actions);
    if (!order) order = slice_compare(a->slot, b->slot);
    if (!order) order = (!a->table || !b->table ? !!a->table - !!b->table : route_table_compare(a->table, b->table));
    return order ? order : slice_compare(a->launched, b->launched);
}
struct lower_rows_rows lower_rows_rows_clone(const struct lower_rows_rows *x) {
    struct lower_rows_rows copy = *x;
    copy.declared = slice_set_clone(copy.declared);
    copy.seen = u32_u32_u32_u32_tuple_set_clone(copy.seen);
    copy.out = lower_error_list_clone(copy.out);
    return copy;
}
bool lower_rows_rows_equal(const struct lower_rows_rows *a, const struct lower_rows_rows *b) {
    return (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && slice_set_equal(a->declared, b->declared) && u64_option_equal(a->drawn, b->drawn) && u32_u32_u32_u32_tuple_set_equal(a->seen, b->seen) && lower_error_list_equal(a->out, b->out);
}
int lower_rows_rows_compare(const struct lower_rows_rows *a, const struct lower_rows_rows *b) {
    int order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = slice_set_compare(a->declared, b->declared);
    if (!order) order = u64_option_compare(a->drawn, b->drawn);
    if (!order) order = u32_u32_u32_u32_tuple_set_compare(a->seen, b->seen);
    return order ? order : lower_error_list_compare(a->out, b->out);
}
struct rows_held rows_held_clone(const struct rows_held *x) {
    struct rows_held copy = *x;
    copy.owning = u32_set_clone(copy.owning);
    copy.styles = slice_set_clone(copy.styles);
    return copy;
}
bool rows_held_equal(const struct rows_held *a, const struct rows_held *b) {
    return u32_set_equal(a->owning, b->owning) && slice_set_equal(a->styles, b->styles);
}
int rows_held_compare(const struct rows_held *a, const struct rows_held *b) {
    int order = u32_set_compare(a->owning, b->owning);
    return order ? order : slice_set_compare(a->styles, b->styles);
}
struct screens_app screens_app_clone(const struct screens_app *x) {
    struct screens_app copy = *x;
    copy.actions = slice_ast_action_ref_map_clone(copy.actions);
    copy.picked = slice_set_clone(copy.picked);
    copy.states = slice_set_clone(copy.states);
    return copy;
}
bool screens_app_equal(const struct screens_app *a, const struct screens_app *b) {
    return (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && slice_ast_action_ref_map_equal(a->actions, b->actions) && slice_set_equal(a->picked, b->picked) && slice_set_equal(a->states, b->states);
}
int screens_app_compare(const struct screens_app *a, const struct screens_app *b) {
    int order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = slice_ast_action_ref_map_compare(a->actions, b->actions);
    if (!order) order = slice_set_compare(a->picked, b->picked);
    return order ? order : slice_set_compare(a->states, b->states);
}
struct screens_reads screens_reads_clone(const struct screens_reads *x) {
    struct screens_reads copy = *x;
    copy.states = slice_set_clone(copy.states);
    return copy;
}
bool screens_reads_equal(const struct screens_reads *a, const struct screens_reads *b) {
    return slice_set_equal(a->states, b->states) && a->data == b->data && a->viewport == b->viewport && a->unknown == b->unknown;
}
int screens_reads_compare(const struct screens_reads *a, const struct screens_reads *b) {
    int order = slice_set_compare(a->states, b->states);
    if (!order) order = (a->data > b->data) - (a->data < b->data);
    if (!order) order = (a->viewport > b->viewport) - (a->viewport < b->viewport);
    return order ? order : (a->unknown > b->unknown) - (a->unknown < b->unknown);
}
struct screens_seen screens_seen_clone(const struct screens_seen *x) {
    return *x;
}
bool screens_seen_equal(const struct screens_seen *a, const struct screens_seen *b) {
    return a->heading == b->heading && a->controls == b->controls;
}
int screens_seen_compare(const struct screens_seen *a, const struct screens_seen *b) {
    int order = (a->heading > b->heading) - (a->heading < b->heading);
    return order ? order : (a->controls > b->controls) - (a->controls < b->controls);
}
struct scroll_bound_parent scroll_bound_parent_clone(const struct scroll_bound_parent *x) {
    struct scroll_bound_parent copy = *x;
    copy.wrappers = syntax_span_slice_bool_triple_list_clone(copy.wrappers);
    return copy;
}
bool scroll_bound_parent_equal(const struct scroll_bound_parent *a, const struct scroll_bound_parent *b) {
    return a->column == b->column && a->definite == b->definite && a->bounded == b->bounded && a->positioned == b->positioned && bool_option_equal(a->nav, b->nav) && syntax_span_slice_bool_triple_list_equal(a->wrappers, b->wrappers) && a->run_bounded == b->run_bounded && a->unfilled == b->unfilled;
}
int scroll_bound_parent_compare(const struct scroll_bound_parent *a, const struct scroll_bound_parent *b) {
    int order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = (a->definite > b->definite) - (a->definite < b->definite);
    if (!order) order = (a->bounded > b->bounded) - (a->bounded < b->bounded);
    if (!order) order = (a->positioned > b->positioned) - (a->positioned < b->positioned);
    if (!order) order = bool_option_compare(a->nav, b->nav);
    if (!order) order = syntax_span_slice_bool_triple_list_compare(a->wrappers, b->wrappers);
    if (!order) order = (a->run_bounded > b->run_bounded) - (a->run_bounded < b->run_bounded);
    return order ? order : (a->unfilled > b->unfilled) - (a->unfilled < b->unfilled);
}
struct flex flex_clone(const struct flex *x) {
    return *x;
}
bool flex_equal(const struct flex *a, const struct flex *b) {
    return f64_option_equal(a->grow, b->grow) && f64_option_equal(a->shrink, b->shrink) && bool_option_equal(a->content, b->content);
}
int flex_compare(const struct flex *a, const struct flex *b) {
    int order = f64_option_compare(a->grow, b->grow);
    if (!order) order = f64_option_compare(a->shrink, b->shrink);
    return order ? order : bool_option_compare(a->content, b->content);
}
struct sounds_piece sounds_piece_clone(const struct sounds_piece *x) {
    return *x;
}
bool sounds_piece_equal(const struct sounds_piece *a, const struct sounds_piece *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SOUNDS_PIECE_TEXT:
        return slice_equal(a->text, b->text);
    default:
        return true;
    }
}
int sounds_piece_compare(const struct sounds_piece *a, const struct sounds_piece *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SOUNDS_PIECE_TEXT: {
        return slice_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct lower_stale_answer_value lower_stale_answer_value_clone(const struct lower_stale_answer_value *x) {
    struct lower_stale_answer_value copy = *x;
    copy.names = slice_set_clone(copy.names);
    return copy;
}
bool lower_stale_answer_value_equal(const struct lower_stale_answer_value *a, const struct lower_stale_answer_value *b) {
    return slice_set_equal(a->names, b->names) && a->tests == b->tests && syntax_span_slice_bool_triple_option_equal(a->read, b->read) && slice_option_equal(a->action, b->action);
}
int lower_stale_answer_value_compare(const struct lower_stale_answer_value *a, const struct lower_stale_answer_value *b) {
    int order = slice_set_compare(a->names, b->names);
    if (!order) order = (a->tests > b->tests) - (a->tests < b->tests);
    if (!order) order = syntax_span_slice_bool_triple_option_compare(a->read, b->read);
    return order ? order : slice_option_compare(a->action, b->action);
}
struct stale_answer_answer stale_answer_answer_clone(const struct stale_answer_answer *x) {
    struct stale_answer_answer copy = *x;
    copy.derives = slice_expr_ref_map_clone(copy.derives);
    copy.turns = slice_set_clone(copy.turns);
    copy.read = slice_u8_pair_syntax_span_slice_bool_triple_option_map_clone(copy.read);
    return copy;
}
bool stale_answer_answer_equal(const struct stale_answer_answer *a, const struct stale_answer_answer *b) {
    return (a->root == b->root || (a->root && b->root && ast_component_equal(a->root, b->root))) && (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && slice_expr_ref_map_equal(a->derives, b->derives) && (a->of == b->of || (a->of && b->of && resource_decl_equal(a->of, b->of))) && slice_set_equal(a->turns, b->turns) && slice_u8_pair_syntax_span_slice_bool_triple_option_map_equal(a->read, b->read);
}
int stale_answer_answer_compare(const struct stale_answer_answer *a, const struct stale_answer_answer *b) {
    int order = (!a->root || !b->root ? !!a->root - !!b->root : ast_component_compare(a->root, b->root));
    if (!order) order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = slice_expr_ref_map_compare(a->derives, b->derives);
    if (!order) order = (!a->of || !b->of ? !!a->of - !!b->of : resource_decl_compare(a->of, b->of));
    if (!order) order = slice_set_compare(a->turns, b->turns);
    return order ? order : slice_u8_pair_syntax_span_slice_bool_triple_option_map_compare(a->read, b->read);
}
struct references references_clone(const struct references *x) {
    struct references copy = *x;
    copy.targets = slice_syntax_span_bool_pair_option_map_clone(copy.targets);
    copy.uses = slice_syntax_span_pair_list_clone(copy.uses);
    return copy;
}
bool references_equal(const struct references *a, const struct references *b) {
    return slice_syntax_span_bool_pair_option_map_equal(a->targets, b->targets) && a->dynamic_id == b->dynamic_id && slice_syntax_span_pair_list_equal(a->uses, b->uses);
}
int references_compare(const struct references *a, const struct references *b) {
    int order = slice_syntax_span_bool_pair_option_map_compare(a->targets, b->targets);
    if (!order) order = (a->dynamic_id > b->dynamic_id) - (a->dynamic_id < b->dynamic_id);
    return order ? order : slice_syntax_span_pair_list_compare(a->uses, b->uses);
}
struct lower_text_styles_text_style lower_text_styles_text_style_clone(const struct lower_text_styles_text_style *x) {
    struct lower_text_styles_text_style copy = *x;
    copy.font = ast_attr_option_clone(copy.font);
    copy.layout = ast_attr_list_clone(copy.layout);
    return copy;
}
bool lower_text_styles_text_style_equal(const struct lower_text_styles_text_style *a, const struct lower_text_styles_text_style *b) {
    return bool_option_equal(a->native, b->native) && ast_attr_option_equal(a->font, b->font) && ast_attr_list_equal(a->layout, b->layout) && bool_option_equal(a->parent_horizontal_flex, b->parent_horizontal_flex);
}
int lower_text_styles_text_style_compare(const struct lower_text_styles_text_style *a, const struct lower_text_styles_text_style *b) {
    int order = bool_option_compare(a->native, b->native);
    if (!order) order = ast_attr_option_compare(a->font, b->font);
    if (!order) order = ast_attr_list_compare(a->layout, b->layout);
    return order ? order : bool_option_compare(a->parent_horizontal_flex, b->parent_horizontal_flex);
}
struct says says_clone(const struct says *x) {
    struct says copy = *x;
    switch (copy.kind) {
    case SAYS_BOUND:
        copy.bound = expr_clone(&copy.bound);
        break;
    default:
        break;
    }
    return copy;
}
bool says_equal(const struct says *a, const struct says *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SAYS_WORDS:
        return slice_equal(a->words, b->words);
    case SAYS_BOUND:
        return expr_equal(&a->bound, &b->bound);
    default:
        return true;
    }
}
int says_compare(const struct says *a, const struct says *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SAYS_WORDS: {
        return slice_compare(a->words, b->words);
    }
    case SAYS_BOUND: {
        return expr_compare(&a->bound, &b->bound);
    }
    default:
        return 0;
    }
}
struct title_walk title_walk_clone(const struct title_walk *x) {
    struct title_walk copy = *x;
    copy.out = syntax_span_list_clone(copy.out);
    return copy;
}
bool title_walk_equal(const struct title_walk *a, const struct title_walk *b) {
    return (a->title == b->title || (a->title && b->title && says_equal(a->title, b->title))) && syntax_span_list_equal(a->out, b->out);
}
int title_walk_compare(const struct title_walk *a, const struct title_walk *b) {
    int order = (!a->title || !b->title ? !!a->title - !!b->title : says_compare(a->title, b->title));
    return order ? order : syntax_span_list_compare(a->out, b->out);
}
struct ancestor ancestor_clone(const struct ancestor *x) {
    struct ancestor copy = *x;
    copy.name = expr_option_clone(copy.name);
    copy.loops = u32_list_clone(copy.loops);
    return copy;
}
bool ancestor_equal(const struct ancestor *a, const struct ancestor *b) {
    return a->target == b->target && expr_option_equal(a->name, b->name) && u32_list_equal(a->loops, b->loops);
}
int ancestor_compare(const struct ancestor *a, const struct ancestor *b) {
    int order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = expr_option_compare(a->name, b->name);
    return order ? order : u32_list_compare(a->loops, b->loops);
}
struct transform_choice_bool_pair_list transform_choice_bool_pair_list_clone(struct transform_choice_bool_pair_list x) {
    struct transform_choice_bool_pair_list copy = COPY(x);
    EACH (item, copy) *item = transform_choice_bool_pair_clone(item);
    return copy;
}
bool transform_choice_bool_pair_list_equal(struct transform_choice_bool_pair_list a, struct transform_choice_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_choice_bool_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_choice_bool_pair_list_compare(struct transform_choice_bool_pair_list a, struct transform_choice_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_choice_bool_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_binding transform_binding_clone(const struct transform_binding *x) {
    struct transform_binding copy = *x;
    copy.rows = size_option_list_clone(copy.rows);
    copy.choices = transform_choice_bool_pair_list_clone(copy.choices);
    return copy;
}
bool transform_binding_equal(const struct transform_binding *a, const struct transform_binding *b) {
    return a->target == b->target && size_option_list_equal(a->rows, b->rows) && syntax_span_equal(a->span, b->span) && a->repeated == b->repeated && transform_choice_bool_pair_list_equal(a->choices, b->choices);
}
int transform_binding_compare(const struct transform_binding *a, const struct transform_binding *b) {
    int order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = size_option_list_compare(a->rows, b->rows);
    if (!order) order = syntax_span_compare(a->span, b->span);
    if (!order) order = (a->repeated > b->repeated) - (a->repeated < b->repeated);
    return order ? order : transform_choice_bool_pair_list_compare(a->choices, b->choices);
}
struct transform_choice transform_choice_clone(const struct transform_choice *x) {
    struct transform_choice copy = *x;
    switch (copy.kind) {
    case TRANSFORM_CHOICE_READ:
        copy.read.second = expr_clone(&copy.read.second);
        break;
    default:
        break;
    }
    return copy;
}
bool transform_choice_equal(const struct transform_choice *a, const struct transform_choice *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TRANSFORM_CHOICE_REGION:
        return a->region == b->region;
    case TRANSFORM_CHOICE_READ:
        return a->read.first == b->read.first && expr_equal(&a->read.second, &b->read.second);
    default:
        return true;
    }
}
int transform_choice_compare(const struct transform_choice *a, const struct transform_choice *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TRANSFORM_CHOICE_REGION: {
        return (a->region > b->region) - (a->region < b->region);
    }
    case TRANSFORM_CHOICE_READ: {
        int order = (a->read.first > b->read.first) - (a->read.first < b->read.first);
        return order ? order : expr_compare(&a->read.second, &b->read.second);
    }
    default:
        return 0;
    }
}
struct transform_local transform_local_clone(const struct transform_local *x) {
    struct transform_local copy = *x;
    copy.dependencies = u32_set_clone(copy.dependencies);
    return copy;
}
bool transform_local_equal(const struct transform_local *a, const struct transform_local *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->symbol, b->symbol) && u32_set_equal(a->dependencies, b->dependencies);
}
int transform_local_compare(const struct transform_local *a, const struct transform_local *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->symbol, b->symbol);
    return order ? order : u32_set_compare(a->dependencies, b->dependencies);
}
struct repetition repetition_clone(const struct repetition *x) {
    struct repetition copy = *x;
    copy.items = expr_list_option_clone(copy.items);
    copy.eligible = size_list_option_clone(copy.eligible);
    return copy;
}
bool repetition_equal(const struct repetition *a, const struct repetition *b) {
    return a->tag == b->tag && expr_list_option_equal(a->items, b->items) && size_list_option_equal(a->eligible, b->eligible) && slice_equal(a->var, b->var) && slice_option_equal(a->index, b->index);
}
int repetition_compare(const struct repetition *a, const struct repetition *b) {
    int order = (a->tag > b->tag) - (a->tag < b->tag);
    if (!order) order = expr_list_option_compare(a->items, b->items);
    if (!order) order = size_list_option_compare(a->eligible, b->eligible);
    if (!order) order = slice_compare(a->var, b->var);
    return order ? order : slice_option_compare(a->index, b->index);
}
struct ancestor_list ancestor_list_clone(struct ancestor_list x) {
    struct ancestor_list copy = COPY(x);
    EACH (item, copy) *item = ancestor_clone(item);
    return copy;
}
bool ancestor_list_equal(struct ancestor_list a, struct ancestor_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ancestor_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ancestor_list_compare(struct ancestor_list a, struct ancestor_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ancestor_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_binding_list transform_binding_list_clone(struct transform_binding_list x) {
    struct transform_binding_list copy = COPY(x);
    EACH (item, copy) *item = transform_binding_clone(item);
    return copy;
}
bool transform_binding_list_equal(struct transform_binding_list a, struct transform_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_binding_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_binding_list_compare(struct transform_binding_list a, struct transform_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_binding_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_local_list transform_local_list_clone(struct transform_local_list x) {
    struct transform_local_list copy = COPY(x);
    EACH (item, copy) *item = transform_local_clone(item);
    return copy;
}
bool transform_local_list_equal(struct transform_local_list a, struct transform_local_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_local_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_local_list_compare(struct transform_local_list a, struct transform_local_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_local_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct repetition_list repetition_list_clone(struct repetition_list x) {
    struct repetition_list copy = COPY(x);
    EACH (item, copy) *item = repetition_clone(item);
    return copy;
}
bool repetition_list_equal(struct repetition_list a, struct repetition_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(repetition_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int repetition_list_compare(struct repetition_list a, struct repetition_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = repetition_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct transform_walk transform_walk_clone(const struct transform_walk *x) {
    struct transform_walk copy = *x;
    copy.scoped = slice_u32_pair_list_clone(copy.scoped);
    copy.styles = style_decl_list_clone(copy.styles);
    copy.ancestors = ancestor_list_clone(copy.ancestors);
    copy.choices = transform_choice_bool_pair_list_clone(copy.choices);
    copy.bindings = transform_binding_list_clone(copy.bindings);
    copy.locals = transform_local_list_clone(copy.locals);
    copy.loops = repetition_list_clone(copy.loops);
    copy.regions = u32_u32_set_pair_list_clone(copy.regions);
    return copy;
}
bool transform_walk_equal(const struct transform_walk *a, const struct transform_walk *b) {
    return slice_u32_pair_list_equal(a->scoped, b->scoped) && style_decl_list_equal(a->styles, b->styles) && a->next == b->next && ancestor_list_equal(a->ancestors, b->ancestors) && transform_choice_bool_pair_list_equal(a->choices, b->choices) && transform_binding_list_equal(a->bindings, b->bindings) && transform_local_list_equal(a->locals, b->locals) && repetition_list_equal(a->loops, b->loops) && u32_u32_set_pair_list_equal(a->regions, b->regions);
}
int transform_walk_compare(const struct transform_walk *a, const struct transform_walk *b) {
    int order = slice_u32_pair_list_compare(a->scoped, b->scoped);
    if (!order) order = style_decl_list_compare(a->styles, b->styles);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = ancestor_list_compare(a->ancestors, b->ancestors);
    if (!order) order = transform_choice_bool_pair_list_compare(a->choices, b->choices);
    if (!order) order = transform_binding_list_compare(a->bindings, b->bindings);
    if (!order) order = transform_local_list_compare(a->locals, b->locals);
    if (!order) order = repetition_list_compare(a->loops, b->loops);
    return order ? order : u32_u32_set_pair_list_compare(a->regions, b->regions);
}
struct transform_drag_element transform_drag_element_clone(const struct transform_drag_element *x) {
    struct transform_drag_element copy = *x;
    copy.rows = ast_attr_list_option_clone(copy.rows);
    return copy;
}
bool transform_drag_element_equal(const struct transform_drag_element *a, const struct transform_drag_element *b) {
    return slice_equal(a->tag, b->tag) && ast_attr_list_option_equal(a->rows, b->rows) && syntax_span_equal(a->span, b->span);
}
int transform_drag_element_compare(const struct transform_drag_element *a, const struct transform_drag_element *b) {
    int order = slice_compare(a->tag, b->tag);
    if (!order) order = ast_attr_list_option_compare(a->rows, b->rows);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct static_style static_style_clone(const struct static_style *x) {
    struct static_style copy = *x;
    copy.props = style_props_clone(&copy.props);
    return copy;
}
bool static_style_equal(const struct static_style *a, const struct static_style *b) {
    return style_props_equal(&a->props, &b->props) && style_mask_equal(&a->unknown, &b->unknown);
}
int static_style_compare(const struct static_style *a, const struct static_style *b) {
    int order = style_props_compare(&a->props, &b->props);
    return order ? order : style_mask_compare(&a->unknown, &b->unknown);
}
struct width_style_index width_style_index_clone(const struct width_style_index *x) {
    struct width_style_index copy = *x;
    switch (copy.kind) {
    case WIDTH_STYLE_INDEX_SLICE:
        copy.slice = style_decl_list_clone(copy.slice);
        break;
    case WIDTH_STYLE_INDEX_MAP:
        copy.map = slice_ast_attr_list_map_clone(copy.map);
        break;
    default:
        break;
    }
    return copy;
}
bool width_style_index_equal(const struct width_style_index *a, const struct width_style_index *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WIDTH_STYLE_INDEX_SLICE:
        return style_decl_list_equal(a->slice, b->slice);
    case WIDTH_STYLE_INDEX_MAP:
        return slice_ast_attr_list_map_equal(a->map, b->map);
    default:
        return true;
    }
}
int width_style_index_compare(const struct width_style_index *a, const struct width_style_index *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WIDTH_STYLE_INDEX_SLICE: {
        return style_decl_list_compare(a->slice, b->slice);
    }
    case WIDTH_STYLE_INDEX_MAP: {
        return slice_ast_attr_list_map_compare(a->map, b->map);
    }
    default:
        return 0;
    }
}
struct attr_slice attr_slice_clone(struct attr_slice x) {
    struct attr_slice copy = x;
    switch (copy.kind) {
    case ATTR_SLICE_DIRECT:
        copy.direct = ast_attr_list_clone(copy.direct);
        break;
    case ATTR_SLICE_REFS:
        copy.refs = ast_attr_ref_list_clone(copy.refs);
        break;
    default:
        break;
    }
    return copy;
}
bool attr_slice_equal(struct attr_slice a, struct attr_slice b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ATTR_SLICE_DIRECT:
        return ast_attr_list_equal(a.direct, b.direct);
    case ATTR_SLICE_REFS:
        return ast_attr_ref_list_equal(a.refs, b.refs);
    default:
        return true;
    }
}
int attr_slice_compare(struct attr_slice a, struct attr_slice b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ATTR_SLICE_DIRECT: {
        return ast_attr_list_compare(a.direct, b.direct);
    }
    case ATTR_SLICE_REFS: {
        return ast_attr_ref_list_compare(a.refs, b.refs);
    }
    default:
        return 0;
    }
}
struct resolved_attrs resolved_attrs_clone(const struct resolved_attrs *x) {
    struct resolved_attrs copy = *x;
    switch (copy.kind) {
    case RESOLVED_ATTRS_PLAIN:
        copy.plain = ast_attr_list_clone(copy.plain);
        break;
    case RESOLVED_ATTRS_MERGED:
        copy.merged = ast_attr_ref_list_clone(copy.merged);
        break;
    default:
        break;
    }
    return copy;
}
bool resolved_attrs_equal(const struct resolved_attrs *a, const struct resolved_attrs *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESOLVED_ATTRS_PLAIN:
        return ast_attr_list_equal(a->plain, b->plain);
    case RESOLVED_ATTRS_MERGED:
        return ast_attr_ref_list_equal(a->merged, b->merged);
    default:
        return true;
    }
}
int resolved_attrs_compare(const struct resolved_attrs *a, const struct resolved_attrs *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESOLVED_ATTRS_PLAIN: {
        return ast_attr_list_compare(a->plain, b->plain);
    }
    case RESOLVED_ATTRS_MERGED: {
        return ast_attr_ref_list_compare(a->merged, b->merged);
    }
    default:
        return 0;
    }
}
struct text_context text_context_clone(struct text_context x) {
    return x;
}
bool text_context_equal(struct text_context a, struct text_context b) {
    return a.inline_ == b.inline_ && a.svg == b.svg && a.web_only == b.web_only;
}
int text_context_compare(struct text_context a, struct text_context b) {
    int order = (a.inline_ > b.inline_) - (a.inline_ < b.inline_);
    if (!order) order = (a.svg > b.svg) - (a.svg < b.svg);
    return order ? order : (a.web_only > b.web_only) - (a.web_only < b.web_only);
}
struct lowered_plan_sites_option_pair lowered_plan_sites_option_pair_clone(const struct lowered_plan_sites_option_pair *x) {
    struct lowered_plan_sites_option_pair copy = *x;
    copy.first = lowered_plan_clone(&copy.first);
    copy.second = sites_option_clone(copy.second);
    return copy;
}
bool lowered_plan_sites_option_pair_equal(const struct lowered_plan_sites_option_pair *a, const struct lowered_plan_sites_option_pair *b) {
    return lowered_plan_equal(&a->first, &b->first) && sites_option_equal(a->second, b->second);
}
int lowered_plan_sites_option_pair_compare(const struct lowered_plan_sites_option_pair *a, const struct lowered_plan_sites_option_pair *b) {
    int order = lowered_plan_compare(&a->first, &b->first);
    return order ? order : sites_option_compare(a->second, b->second);
}
struct surface_type_list surface_type_list_clone(struct surface_type_list x) {
    struct surface_type_list copy = COPY(x);
    EACH (item, copy) *item = surface_type_clone(item);
    return copy;
}
bool surface_type_list_equal(struct surface_type_list a, struct surface_type_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(surface_type_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int surface_type_list_compare(struct surface_type_list a, struct surface_type_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = surface_type_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_surface_type_pair slice_surface_type_pair_clone(const struct slice_surface_type_pair *x) {
    struct slice_surface_type_pair copy = *x;
    copy.second = surface_type_clone(&copy.second);
    return copy;
}
bool slice_surface_type_pair_equal(const struct slice_surface_type_pair *a, const struct slice_surface_type_pair *b) {
    return slice_equal(a->first, b->first) && surface_type_equal(&a->second, &b->second);
}
int slice_surface_type_pair_compare(const struct slice_surface_type_pair *a, const struct slice_surface_type_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : surface_type_compare(&a->second, &b->second);
}
struct plan_sites_pair plan_sites_pair_clone(const struct plan_sites_pair *x) {
    struct plan_sites_pair copy = *x;
    copy.first = plan_clone(&copy.first);
    copy.second = sites_clone(&copy.second);
    return copy;
}
bool plan_sites_pair_equal(const struct plan_sites_pair *a, const struct plan_sites_pair *b) {
    return plan_equal(&a->first, &b->first) && sites_equal(&a->second, &b->second);
}
int plan_sites_pair_compare(const struct plan_sites_pair *a, const struct plan_sites_pair *b) {
    int order = plan_compare(&a->first, &b->first);
    return order ? order : sites_compare(&a->second, &b->second);
}
struct generated_style_id_sites_origin_pair generated_style_id_sites_origin_pair_clone(const struct generated_style_id_sites_origin_pair *x) {
    struct generated_style_id_sites_origin_pair copy = *x;
    copy.second = sites_origin_clone(&copy.second);
    return copy;
}
bool generated_style_id_sites_origin_pair_equal(const struct generated_style_id_sites_origin_pair *a, const struct generated_style_id_sites_origin_pair *b) {
    return a->first == b->first && sites_origin_equal(&a->second, &b->second);
}
int generated_style_id_sites_origin_pair_compare(const struct generated_style_id_sites_origin_pair *a, const struct generated_style_id_sites_origin_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : sites_origin_compare(&a->second, &b->second);
}
struct slice_generated_style_id_sites_origin_pair_list_pair slice_generated_style_id_sites_origin_pair_list_pair_clone(const struct slice_generated_style_id_sites_origin_pair_list_pair *x) {
    struct slice_generated_style_id_sites_origin_pair_list_pair copy = *x;
    copy.second = generated_style_id_sites_origin_pair_list_clone(copy.second);
    return copy;
}
bool slice_generated_style_id_sites_origin_pair_list_pair_equal(const struct slice_generated_style_id_sites_origin_pair_list_pair *a, const struct slice_generated_style_id_sites_origin_pair_list_pair *b) {
    return slice_equal(a->first, b->first) && generated_style_id_sites_origin_pair_list_equal(a->second, b->second);
}
int slice_generated_style_id_sites_origin_pair_list_pair_compare(const struct slice_generated_style_id_sites_origin_pair_list_pair *a, const struct slice_generated_style_id_sites_origin_pair_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : generated_style_id_sites_origin_pair_list_compare(a->second, b->second);
}
struct fonts_list fonts_list_clone(struct fonts_list x) {
    struct fonts_list copy = COPY(x);
    EACH (item, copy) *item = fonts_clone(item);
    return copy;
}
bool fonts_list_equal(struct fonts_list a, struct fonts_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fonts_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fonts_list_compare(struct fonts_list a, struct fonts_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fonts_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_platform_source_list_map slice_platform_source_list_map_clone(struct slice_platform_source_list_map x) {
    struct slice_platform_source_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = platform_source_list_clone(item->value);
    }
    return copy;
}
bool slice_platform_source_list_map_equal(struct slice_platform_source_list_map a, struct slice_platform_source_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && platform_source_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_platform_source_list_map_compare(struct slice_platform_source_list_map a, struct slice_platform_source_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = platform_source_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct platform_source_list platform_source_list_clone(struct platform_source_list x) {
    struct platform_source_list copy = COPY(x);
    return copy;
}
bool platform_source_list_equal(struct platform_source_list a, struct platform_source_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(platform_source_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int platform_source_list_compare(struct platform_source_list a, struct platform_source_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = platform_source_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_lower_slot_row_list_pair_list slice_lower_slot_row_list_pair_list_clone(struct slice_lower_slot_row_list_pair_list x) {
    struct slice_lower_slot_row_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_lower_slot_row_list_pair_clone(item);
    return copy;
}
bool slice_lower_slot_row_list_pair_list_equal(struct slice_lower_slot_row_list_pair_list a, struct slice_lower_slot_row_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_lower_slot_row_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_lower_slot_row_list_pair_list_compare(struct slice_lower_slot_row_list_pair_list a, struct slice_lower_slot_row_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_lower_slot_row_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_lower_slot_row_list_pair_list_option slice_lower_slot_row_list_pair_list_option_clone(struct slice_lower_slot_row_list_pair_list_option x) {
    struct slice_lower_slot_row_list_pair_list_option copy = x;
    if (copy.some) copy.value = slice_lower_slot_row_list_pair_list_clone(copy.value);
    return copy;
}
bool slice_lower_slot_row_list_pair_list_option_equal(struct slice_lower_slot_row_list_pair_list_option a, struct slice_lower_slot_row_list_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_lower_slot_row_list_pair_list_equal(a.value, b.value));
}
int slice_lower_slot_row_list_pair_list_option_compare(struct slice_lower_slot_row_list_pair_list_option a, struct slice_lower_slot_row_list_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_lower_slot_row_list_pair_list_compare(a.value, b.value);
}
struct lower_slot_row_list lower_slot_row_list_clone(struct lower_slot_row_list x) {
    struct lower_slot_row_list copy = COPY(x);
    return copy;
}
bool lower_slot_row_list_equal(struct lower_slot_row_list a, struct lower_slot_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_slot_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_slot_row_list_compare(struct lower_slot_row_list a, struct lower_slot_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_slot_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_lower_slot_row_list_pair slice_lower_slot_row_list_pair_clone(const struct slice_lower_slot_row_list_pair *x) {
    struct slice_lower_slot_row_list_pair copy = *x;
    copy.second = lower_slot_row_list_clone(copy.second);
    return copy;
}
bool slice_lower_slot_row_list_pair_equal(const struct slice_lower_slot_row_list_pair *a, const struct slice_lower_slot_row_list_pair *b) {
    return slice_equal(a->first, b->first) && lower_slot_row_list_equal(a->second, b->second);
}
int slice_lower_slot_row_list_pair_compare(const struct slice_lower_slot_row_list_pair *a, const struct slice_lower_slot_row_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : lower_slot_row_list_compare(a->second, b->second);
}
struct u32_u32_lower_error_triple_list u32_u32_lower_error_triple_list_clone(struct u32_u32_lower_error_triple_list x) {
    struct u32_u32_lower_error_triple_list copy = COPY(x);
    return copy;
}
bool u32_u32_lower_error_triple_list_equal(struct u32_u32_lower_error_triple_list a, struct u32_u32_lower_error_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_lower_error_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_u32_lower_error_triple_list_compare(struct u32_u32_lower_error_triple_list a, struct u32_u32_lower_error_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_lower_error_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_lower_error_triple u32_u32_lower_error_triple_clone(const struct u32_u32_lower_error_triple *x) {
    return *x;
}
bool u32_u32_lower_error_triple_equal(const struct u32_u32_lower_error_triple *a, const struct u32_u32_lower_error_triple *b) {
    return a->first == b->first && a->second == b->second && lower_error_equal(&a->third, &b->third);
}
int u32_u32_lower_error_triple_compare(const struct u32_u32_lower_error_triple *a, const struct u32_u32_lower_error_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : lower_error_compare(&a->third, &b->third);
}
struct assert_item_list assert_item_list_clone(struct assert_item_list x) {
    struct assert_item_list copy = COPY(x);
    return copy;
}
bool assert_item_list_equal(struct assert_item_list a, struct assert_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(assert_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int assert_item_list_compare(struct assert_item_list a, struct assert_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = assert_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_assert_item_list_pair plan_assert_item_list_pair_clone(const struct plan_assert_item_list_pair *x) {
    struct plan_assert_item_list_pair copy = *x;
    copy.first = plan_clone(&copy.first);
    copy.second = assert_item_list_clone(copy.second);
    return copy;
}
bool plan_assert_item_list_pair_equal(const struct plan_assert_item_list_pair *a, const struct plan_assert_item_list_pair *b) {
    return plan_equal(&a->first, &b->first) && assert_item_list_equal(a->second, b->second);
}
int plan_assert_item_list_pair_compare(const struct plan_assert_item_list_pair *a, const struct plan_assert_item_list_pair *b) {
    int order = plan_compare(&a->first, &b->first);
    return order ? order : assert_item_list_compare(a->second, b->second);
}
struct plan_assert_item_list_pair_option plan_assert_item_list_pair_option_clone(struct plan_assert_item_list_pair_option x) {
    struct plan_assert_item_list_pair_option copy = x;
    if (copy.some) copy.value = plan_assert_item_list_pair_clone(&copy.value);
    return copy;
}
bool plan_assert_item_list_pair_option_equal(struct plan_assert_item_list_pair_option a, struct plan_assert_item_list_pair_option b) {
    return a.some == b.some && (!a.some || plan_assert_item_list_pair_equal(&a.value, &b.value));
}
int plan_assert_item_list_pair_option_compare(struct plan_assert_item_list_pair_option a, struct plan_assert_item_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_assert_item_list_pair_compare(&a.value, &b.value);
}
struct route_pages_item_list route_pages_item_list_clone(struct route_pages_item_list x) {
    struct route_pages_item_list copy = COPY(x);
    return copy;
}
bool route_pages_item_list_equal(struct route_pages_item_list a, struct route_pages_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_pages_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_pages_item_list_compare(struct route_pages_item_list a, struct route_pages_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_pages_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct plan_route_pages_item_list_pair plan_route_pages_item_list_pair_clone(const struct plan_route_pages_item_list_pair *x) {
    struct plan_route_pages_item_list_pair copy = *x;
    copy.first = plan_clone(&copy.first);
    copy.second = route_pages_item_list_clone(copy.second);
    return copy;
}
bool plan_route_pages_item_list_pair_equal(const struct plan_route_pages_item_list_pair *a, const struct plan_route_pages_item_list_pair *b) {
    return plan_equal(&a->first, &b->first) && route_pages_item_list_equal(a->second, b->second);
}
int plan_route_pages_item_list_pair_compare(const struct plan_route_pages_item_list_pair *a, const struct plan_route_pages_item_list_pair *b) {
    int order = plan_compare(&a->first, &b->first);
    return order ? order : route_pages_item_list_compare(a->second, b->second);
}
struct plan_route_pages_item_list_pair_option plan_route_pages_item_list_pair_option_clone(struct plan_route_pages_item_list_pair_option x) {
    struct plan_route_pages_item_list_pair_option copy = x;
    if (copy.some) copy.value = plan_route_pages_item_list_pair_clone(&copy.value);
    return copy;
}
bool plan_route_pages_item_list_pair_option_equal(struct plan_route_pages_item_list_pair_option a, struct plan_route_pages_item_list_pair_option b) {
    return a.some == b.some && (!a.some || plan_route_pages_item_list_pair_equal(&a.value, &b.value));
}
int plan_route_pages_item_list_pair_option_compare(struct plan_route_pages_item_list_pair_option a, struct plan_route_pages_item_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plan_route_pages_item_list_pair_compare(&a.value, &b.value);
}
struct lower_text_styles_text_style_option lower_text_styles_text_style_option_clone(struct lower_text_styles_text_style_option x) {
    struct lower_text_styles_text_style_option copy = x;
    if (copy.some) copy.value = lower_text_styles_text_style_clone(&copy.value);
    return copy;
}
bool lower_text_styles_text_style_option_equal(struct lower_text_styles_text_style_option a, struct lower_text_styles_text_style_option b) {
    return a.some == b.some && (!a.some || lower_text_styles_text_style_equal(&a.value, &b.value));
}
int lower_text_styles_text_style_option_compare(struct lower_text_styles_text_style_option a, struct lower_text_styles_text_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_text_styles_text_style_compare(&a.value, &b.value);
}
struct slice_scoped_property_map slice_scoped_property_map_clone(struct slice_scoped_property_map x) {
    struct slice_scoped_property_map copy = COPY(x);
    EACH (item, copy) {
        item->value = scoped_property_clone(&item->value);
    }
    return copy;
}
bool slice_scoped_property_map_equal(struct slice_scoped_property_map a, struct slice_scoped_property_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && scoped_property_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_scoped_property_map_compare(struct slice_scoped_property_map a, struct slice_scoped_property_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = scoped_property_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_context_key_pair slice_context_key_pair_clone(struct slice_context_key_pair x) {
    return x;
}
bool slice_context_key_pair_equal(struct slice_context_key_pair a, struct slice_context_key_pair b) {
    return slice_equal(a.first, b.first) && context_key_equal(a.second, b.second);
}
int slice_context_key_pair_compare(struct slice_context_key_pair a, struct slice_context_key_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : context_key_compare(a.second, b.second);
}
struct slice_parents_pair slice_parents_pair_clone(struct slice_parents_pair x) {
    return x;
}
bool slice_parents_pair_equal(struct slice_parents_pair a, struct slice_parents_pair b) {
    return slice_equal(a.first, b.first) && parents_equal(a.second, b.second);
}
int slice_parents_pair_compare(struct slice_parents_pair a, struct slice_parents_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : parents_compare(a.second, b.second);
}
struct lower_error_option lower_error_option_clone(struct lower_error_option x) {
    return x;
}
bool lower_error_option_equal(struct lower_error_option a, struct lower_error_option b) {
    return a.some == b.some && (!a.some || lower_error_equal(&a.value, &b.value));
}
int lower_error_option_compare(struct lower_error_option a, struct lower_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_error_compare(&a.value, &b.value);
}
struct lower_error_list_lower_error_list_pair lower_error_list_lower_error_list_pair_clone(const struct lower_error_list_lower_error_list_pair *x) {
    struct lower_error_list_lower_error_list_pair copy = *x;
    copy.first = lower_error_list_clone(copy.first);
    copy.second = lower_error_list_clone(copy.second);
    return copy;
}
bool lower_error_list_lower_error_list_pair_equal(const struct lower_error_list_lower_error_list_pair *a, const struct lower_error_list_lower_error_list_pair *b) {
    return lower_error_list_equal(a->first, b->first) && lower_error_list_equal(a->second, b->second);
}
int lower_error_list_lower_error_list_pair_compare(const struct lower_error_list_lower_error_list_pair *a, const struct lower_error_list_lower_error_list_pair *b) {
    int order = lower_error_list_compare(a->first, b->first);
    return order ? order : lower_error_list_compare(a->second, b->second);
}
struct state_target_option state_target_option_clone(struct state_target_option x) {
    return x;
}
bool state_target_option_equal(struct state_target_option a, struct state_target_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int state_target_option_compare(struct state_target_option a, struct state_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct lower_lowerer_ref_slice_pair lower_lowerer_ref_slice_pair_clone(struct lower_lowerer_ref_slice_pair x) {
    return x;
}
bool lower_lowerer_ref_slice_pair_equal(struct lower_lowerer_ref_slice_pair a, struct lower_lowerer_ref_slice_pair b) {
    return (a.first == b.first || (a.first && b.first && lower_lowerer_equal(a.first, b.first))) && slice_equal(a.second, b.second);
}
int lower_lowerer_ref_slice_pair_compare(struct lower_lowerer_ref_slice_pair a, struct lower_lowerer_ref_slice_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : lower_lowerer_compare(a.first, b.first));
    return order ? order : slice_compare(a.second, b.second);
}
struct lower_lowerer_ref_slice_pair_option lower_lowerer_ref_slice_pair_option_clone(struct lower_lowerer_ref_slice_pair_option x) {
    return x;
}
bool lower_lowerer_ref_slice_pair_option_equal(struct lower_lowerer_ref_slice_pair_option a, struct lower_lowerer_ref_slice_pair_option b) {
    return a.some == b.some && (!a.some || lower_lowerer_ref_slice_pair_equal(a.value, b.value));
}
int lower_lowerer_ref_slice_pair_option_compare(struct lower_lowerer_ref_slice_pair_option a, struct lower_lowerer_ref_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_lowerer_ref_slice_pair_compare(a.value, b.value);
}
struct slice_selection_choice_map slice_selection_choice_map_clone(struct slice_selection_choice_map x) {
    struct slice_selection_choice_map copy = COPY(x);
    EACH (item, copy) {
        item->value = selection_choice_clone(&item->value);
    }
    return copy;
}
bool slice_selection_choice_map_equal(struct slice_selection_choice_map a, struct slice_selection_choice_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && selection_choice_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_selection_choice_map_compare(struct slice_selection_choice_map a, struct slice_selection_choice_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = selection_choice_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sites_origin_list_option sites_origin_list_option_clone(struct sites_origin_list_option x) {
    struct sites_origin_list_option copy = x;
    if (copy.some) copy.value = sites_origin_list_clone(copy.value);
    return copy;
}
bool sites_origin_list_option_equal(struct sites_origin_list_option a, struct sites_origin_list_option b) {
    return a.some == b.some && (!a.some || sites_origin_list_equal(a.value, b.value));
}
int sites_origin_list_option_compare(struct sites_origin_list_option a, struct sites_origin_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sites_origin_list_compare(a.value, b.value);
}
struct slice_syntax_span_context_key_option_slice_option_triple_list_map slice_syntax_span_context_key_option_slice_option_triple_list_map_clone(struct slice_syntax_span_context_key_option_slice_option_triple_list_map x) {
    struct slice_syntax_span_context_key_option_slice_option_triple_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_context_key_option_slice_option_triple_list_clone(item->value);
    }
    return copy;
}
bool slice_syntax_span_context_key_option_slice_option_triple_list_map_equal(struct slice_syntax_span_context_key_option_slice_option_triple_list_map a, struct slice_syntax_span_context_key_option_slice_option_triple_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_context_key_option_slice_option_triple_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_context_key_option_slice_option_triple_list_map_compare(struct slice_syntax_span_context_key_option_slice_option_triple_list_map a, struct slice_syntax_span_context_key_option_slice_option_triple_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_context_key_option_slice_option_triple_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_context_key_option_slice_option_triple_list syntax_span_context_key_option_slice_option_triple_list_clone(struct syntax_span_context_key_option_slice_option_triple_list x) {
    struct syntax_span_context_key_option_slice_option_triple_list copy = COPY(x);
    return copy;
}
bool syntax_span_context_key_option_slice_option_triple_list_equal(struct syntax_span_context_key_option_slice_option_triple_list a, struct syntax_span_context_key_option_slice_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_context_key_option_slice_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_context_key_option_slice_option_triple_list_compare(struct syntax_span_context_key_option_slice_option_triple_list a, struct syntax_span_context_key_option_slice_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_context_key_option_slice_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct context_key_option context_key_option_clone(struct context_key_option x) {
    return x;
}
bool context_key_option_equal(struct context_key_option a, struct context_key_option b) {
    return a.some == b.some && (!a.some || context_key_equal(a.value, b.value));
}
int context_key_option_compare(struct context_key_option a, struct context_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return context_key_compare(a.value, b.value);
}
struct syntax_span_context_key_option_slice_option_triple syntax_span_context_key_option_slice_option_triple_clone(const struct syntax_span_context_key_option_slice_option_triple *x) {
    return *x;
}
bool syntax_span_context_key_option_slice_option_triple_equal(const struct syntax_span_context_key_option_slice_option_triple *a, const struct syntax_span_context_key_option_slice_option_triple *b) {
    return syntax_span_equal(a->first, b->first) && context_key_option_equal(a->second, b->second) && slice_option_equal(a->third, b->third);
}
int syntax_span_context_key_option_slice_option_triple_compare(const struct syntax_span_context_key_option_slice_option_triple *a, const struct syntax_span_context_key_option_slice_option_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = context_key_option_compare(a->second, b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct slice_syntax_span_context_key_option_slice_tuple_list slice_syntax_span_context_key_option_slice_tuple_list_clone(struct slice_syntax_span_context_key_option_slice_tuple_list x) {
    struct slice_syntax_span_context_key_option_slice_tuple_list copy = COPY(x);
    return copy;
}
bool slice_syntax_span_context_key_option_slice_tuple_list_equal(struct slice_syntax_span_context_key_option_slice_tuple_list a, struct slice_syntax_span_context_key_option_slice_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_syntax_span_context_key_option_slice_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_syntax_span_context_key_option_slice_tuple_list_compare(struct slice_syntax_span_context_key_option_slice_tuple_list a, struct slice_syntax_span_context_key_option_slice_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_syntax_span_context_key_option_slice_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_context_key_option_slice_tuple slice_syntax_span_context_key_option_slice_tuple_clone(const struct slice_syntax_span_context_key_option_slice_tuple *x) {
    return *x;
}
bool slice_syntax_span_context_key_option_slice_tuple_equal(const struct slice_syntax_span_context_key_option_slice_tuple *a, const struct slice_syntax_span_context_key_option_slice_tuple *b) {
    return slice_equal(a->first, b->first) && syntax_span_equal(a->second, b->second) && context_key_option_equal(a->third, b->third) && slice_equal(a->fourth, b->fourth);
}
int slice_syntax_span_context_key_option_slice_tuple_compare(const struct slice_syntax_span_context_key_option_slice_tuple *a, const struct slice_syntax_span_context_key_option_slice_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = syntax_span_compare(a->second, b->second);
    if (!order) order = context_key_option_compare(a->third, b->third);
    return order ? order : slice_compare(a->fourth, b->fourth);
}
struct slice_syntax_span_bool_triple_context_key_map_option slice_syntax_span_bool_triple_context_key_map_option_clone(struct slice_syntax_span_bool_triple_context_key_map_option x) {
    struct slice_syntax_span_bool_triple_context_key_map_option copy = x;
    if (copy.some) copy.value = slice_syntax_span_bool_triple_context_key_map_clone(copy.value);
    return copy;
}
bool slice_syntax_span_bool_triple_context_key_map_option_equal(struct slice_syntax_span_bool_triple_context_key_map_option a, struct slice_syntax_span_bool_triple_context_key_map_option b) {
    return a.some == b.some && (!a.some || slice_syntax_span_bool_triple_context_key_map_equal(a.value, b.value));
}
int slice_syntax_span_bool_triple_context_key_map_option_compare(struct slice_syntax_span_bool_triple_context_key_map_option a, struct slice_syntax_span_bool_triple_context_key_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_syntax_span_bool_triple_context_key_map_compare(a.value, b.value);
}
struct components_admit_prepared_option components_admit_prepared_option_clone(struct components_admit_prepared_option x) {
    struct components_admit_prepared_option copy = x;
    if (copy.some) copy.value = components_admit_prepared_clone(&copy.value);
    return copy;
}
bool components_admit_prepared_option_equal(struct components_admit_prepared_option a, struct components_admit_prepared_option b) {
    return a.some == b.some && (!a.some || components_admit_prepared_equal(&a.value, &b.value));
}
int components_admit_prepared_option_compare(struct components_admit_prepared_option a, struct components_admit_prepared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return components_admit_prepared_compare(&a.value, &b.value);
}
struct drawings_option drawings_option_clone(struct drawings_option x) {
    struct drawings_option copy = x;
    if (copy.some) copy.value = drawings_clone(&copy.value);
    return copy;
}
bool drawings_option_equal(struct drawings_option a, struct drawings_option b) {
    return a.some == b.some && (!a.some || drawings_equal(&a.value, &b.value));
}
int drawings_option_compare(struct drawings_option a, struct drawings_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return drawings_compare(&a.value, &b.value);
}
struct shared_inputs_option shared_inputs_option_clone(struct shared_inputs_option x) {
    struct shared_inputs_option copy = x;
    if (copy.some) copy.value = shared_inputs_clone(&copy.value);
    return copy;
}
bool shared_inputs_option_equal(struct shared_inputs_option a, struct shared_inputs_option b) {
    return a.some == b.some && (!a.some || shared_inputs_equal(&a.value, &b.value));
}
int shared_inputs_option_compare(struct shared_inputs_option a, struct shared_inputs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shared_inputs_compare(&a.value, &b.value);
}
struct role_edit_option role_edit_option_clone(struct role_edit_option x) {
    return x;
}
bool role_edit_option_equal(struct role_edit_option a, struct role_edit_option b) {
    return a.some == b.some && (!a.some || role_edit_equal(&a.value, &b.value));
}
int role_edit_option_compare(struct role_edit_option a, struct role_edit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return role_edit_compare(&a.value, &b.value);
}
struct edits_fix_option edits_fix_option_clone(struct edits_fix_option x) {
    return x;
}
bool edits_fix_option_equal(struct edits_fix_option a, struct edits_fix_option b) {
    return a.some == b.some && (!a.some || edits_fix_equal(&a.value, &b.value));
}
int edits_fix_option_compare(struct edits_fix_option a, struct edits_fix_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return edits_fix_compare(&a.value, &b.value);
}
struct capture_sites_profile_component_tier_triple capture_sites_profile_component_tier_triple_clone(struct capture_sites_profile_component_tier_triple x) {
    return x;
}
bool capture_sites_profile_component_tier_triple_equal(struct capture_sites_profile_component_tier_triple a, struct capture_sites_profile_component_tier_triple b) {
    return capture_sites_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int capture_sites_profile_component_tier_triple_compare(struct capture_sites_profile_component_tier_triple a, struct capture_sites_profile_component_tier_triple b) {
    int order = capture_sites_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct plan_sites_option_pair_lower_error_list_result plan_sites_option_pair_lower_error_list_result_clone(const struct plan_sites_option_pair_lower_error_list_result *x) {
    struct plan_sites_option_pair_lower_error_list_result copy = *x;
    if (copy.ok) copy.value = plan_sites_option_pair_clone(&copy.value);
    if (!copy.ok) copy.error = lower_error_list_clone(copy.error);
    return copy;
}
bool plan_sites_option_pair_lower_error_list_result_equal(const struct plan_sites_option_pair_lower_error_list_result *a, const struct plan_sites_option_pair_lower_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? plan_sites_option_pair_equal(&a->value, &b->value) : lower_error_list_equal(a->error, b->error);
}
int plan_sites_option_pair_lower_error_list_result_compare(const struct plan_sites_option_pair_lower_error_list_result *a, const struct plan_sites_option_pair_lower_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? plan_sites_option_pair_compare(&a->value, &b->value) : lower_error_list_compare(a->error, b->error);
}
struct font_use_list font_use_list_clone(struct font_use_list x) {
    struct font_use_list copy = COPY(x);
    EACH (item, copy) *item = font_use_clone(item);
    return copy;
}
bool font_use_list_equal(struct font_use_list a, struct font_use_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_use_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int font_use_list_compare(struct font_use_list a, struct font_use_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_use_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct declared_font_option declared_font_option_clone(struct declared_font_option x) {
    struct declared_font_option copy = x;
    if (copy.some) copy.value = declared_font_clone(&copy.value);
    return copy;
}
bool declared_font_option_equal(struct declared_font_option a, struct declared_font_option b) {
    return a.some == b.some && (!a.some || declared_font_equal(&a.value, &b.value));
}
int declared_font_option_compare(struct declared_font_option a, struct declared_font_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return declared_font_compare(&a.value, &b.value);
}
struct font_use_unit_list font_use_unit_list_clone(struct font_use_unit_list x) {
    struct font_use_unit_list copy = COPY(x);
    return copy;
}
bool font_use_unit_list_equal(struct font_use_unit_list a, struct font_use_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_use_unit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int font_use_unit_list_compare(struct font_use_unit_list a, struct font_use_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_use_unit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stray_option stray_option_clone(struct stray_option x) {
    return x;
}
bool stray_option_equal(struct stray_option a, struct stray_option b) {
    return a.some == b.some && (!a.some || stray_equal(&a.value, &b.value));
}
int stray_option_compare(struct stray_option a, struct stray_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stray_compare(&a.value, &b.value);
}
struct inset_sheet_option inset_sheet_option_clone(struct inset_sheet_option x) {
    return x;
}
bool inset_sheet_option_equal(struct inset_sheet_option a, struct inset_sheet_option b) {
    return a.some == b.some && (!a.some || inset_sheet_equal(&a.value, &b.value));
}
int inset_sheet_option_compare(struct inset_sheet_option a, struct inset_sheet_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inset_sheet_compare(&a.value, &b.value);
}
struct ast_attr_ref_how_pair ast_attr_ref_how_pair_clone(const struct ast_attr_ref_how_pair *x) {
    return *x;
}
bool ast_attr_ref_how_pair_equal(const struct ast_attr_ref_how_pair *a, const struct ast_attr_ref_how_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_attr_equal(a->first, b->first))) && a->second == b->second;
}
int ast_attr_ref_how_pair_compare(const struct ast_attr_ref_how_pair *a, const struct ast_attr_ref_how_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_attr_compare(a->first, b->first));
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct ast_attr_ref_how_pair_option ast_attr_ref_how_pair_option_clone(struct ast_attr_ref_how_pair_option x) {
    return x;
}
bool ast_attr_ref_how_pair_option_equal(struct ast_attr_ref_how_pair_option a, struct ast_attr_ref_how_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_ref_how_pair_equal(&a.value, &b.value));
}
int ast_attr_ref_how_pair_option_compare(struct ast_attr_ref_how_pair_option a, struct ast_attr_ref_how_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_ref_how_pair_compare(&a.value, &b.value);
}
struct count_count_pair_list count_count_pair_list_clone(struct count_count_pair_list x) {
    struct count_count_pair_list copy = COPY(x);
    EACH (item, copy) *item = count_count_pair_clone(item);
    return copy;
}
bool count_count_pair_list_equal(struct count_count_pair_list a, struct count_count_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(count_count_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int count_count_pair_list_compare(struct count_count_pair_list a, struct count_count_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = count_count_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct count_count_pair count_count_pair_clone(const struct count_count_pair *x) {
    struct count_count_pair copy = *x;
    copy.first = count_clone(&copy.first);
    copy.second = count_clone(&copy.second);
    return copy;
}
bool count_count_pair_equal(const struct count_count_pair *a, const struct count_count_pair *b) {
    return count_equal(&a->first, &b->first) && count_equal(&a->second, &b->second);
}
int count_count_pair_compare(const struct count_count_pair *a, const struct count_count_pair *b) {
    int order = count_compare(&a->first, &b->first);
    return order ? order : count_compare(&a->second, &b->second);
}
struct look_option look_option_clone(struct look_option x) {
    return x;
}
bool look_option_equal(struct look_option a, struct look_option b) {
    return a.some == b.some && (!a.some || look_equal(a.value, b.value));
}
int look_option_compare(struct look_option a, struct look_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return look_compare(a.value, b.value);
}
struct svg_option svg_option_clone(struct svg_option x) {
    return x;
}
bool svg_option_equal(struct svg_option a, struct svg_option b) {
    return a.some == b.some && (!a.some || svg_equal(&a.value, &b.value));
}
int svg_option_compare(struct svg_option a, struct svg_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return svg_compare(&a.value, &b.value);
}
struct icons_resolved_option icons_resolved_option_clone(struct icons_resolved_option x) {
    return x;
}
bool icons_resolved_option_equal(struct icons_resolved_option a, struct icons_resolved_option b) {
    return a.some == b.some && (!a.some || icons_resolved_equal(&a.value, &b.value));
}
int icons_resolved_option_compare(struct icons_resolved_option a, struct icons_resolved_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return icons_resolved_compare(&a.value, &b.value);
}
struct keyframes_constant_option keyframes_constant_option_clone(struct keyframes_constant_option x) {
    struct keyframes_constant_option copy = x;
    if (copy.some) copy.value = keyframes_constant_clone(&copy.value);
    return copy;
}
bool keyframes_constant_option_equal(struct keyframes_constant_option a, struct keyframes_constant_option b) {
    return a.some == b.some && (!a.some || keyframes_constant_equal(&a.value, &b.value));
}
int keyframes_constant_option_compare(struct keyframes_constant_option a, struct keyframes_constant_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return keyframes_constant_compare(&a.value, &b.value);
}
struct slice_keyframes_constant_pair_list slice_keyframes_constant_pair_list_clone(struct slice_keyframes_constant_pair_list x) {
    struct slice_keyframes_constant_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_keyframes_constant_pair_clone(item);
    return copy;
}
bool slice_keyframes_constant_pair_list_equal(struct slice_keyframes_constant_pair_list a, struct slice_keyframes_constant_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_keyframes_constant_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_keyframes_constant_pair_list_compare(struct slice_keyframes_constant_pair_list a, struct slice_keyframes_constant_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_keyframes_constant_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_keyframes_constant_pair slice_keyframes_constant_pair_clone(const struct slice_keyframes_constant_pair *x) {
    struct slice_keyframes_constant_pair copy = *x;
    copy.second = keyframes_constant_clone(&copy.second);
    return copy;
}
bool slice_keyframes_constant_pair_equal(const struct slice_keyframes_constant_pair *a, const struct slice_keyframes_constant_pair *b) {
    return slice_equal(a->first, b->first) && keyframes_constant_equal(&a->second, &b->second);
}
int slice_keyframes_constant_pair_compare(const struct slice_keyframes_constant_pair *a, const struct slice_keyframes_constant_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : keyframes_constant_compare(&a->second, &b->second);
}
struct slice_declared_view_map_option slice_declared_view_map_option_clone(struct slice_declared_view_map_option x) {
    struct slice_declared_view_map_option copy = x;
    if (copy.some) copy.value = slice_declared_view_map_clone(copy.value);
    return copy;
}
bool slice_declared_view_map_option_equal(struct slice_declared_view_map_option a, struct slice_declared_view_map_option b) {
    return a.some == b.some && (!a.some || slice_declared_view_map_equal(a.value, b.value));
}
int slice_declared_view_map_option_compare(struct slice_declared_view_map_option a, struct slice_declared_view_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_declared_view_map_compare(a.value, b.value);
}
struct slice_types_ty_arm_binding_source_triple_list slice_types_ty_arm_binding_source_triple_list_clone(struct slice_types_ty_arm_binding_source_triple_list x) {
    struct slice_types_ty_arm_binding_source_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_types_ty_arm_binding_source_triple_clone(item);
    return copy;
}
bool slice_types_ty_arm_binding_source_triple_list_equal(struct slice_types_ty_arm_binding_source_triple_list a, struct slice_types_ty_arm_binding_source_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_types_ty_arm_binding_source_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_types_ty_arm_binding_source_triple_list_compare(struct slice_types_ty_arm_binding_source_triple_list a, struct slice_types_ty_arm_binding_source_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_types_ty_arm_binding_source_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_arm_binding_source_triple slice_types_ty_arm_binding_source_triple_clone(const struct slice_types_ty_arm_binding_source_triple *x) {
    struct slice_types_ty_arm_binding_source_triple copy = *x;
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool slice_types_ty_arm_binding_source_triple_equal(const struct slice_types_ty_arm_binding_source_triple *a, const struct slice_types_ty_arm_binding_source_triple *b) {
    return slice_equal(a->first, b->first) && types_ty_equal(&a->second, &b->second) && arm_binding_source_equal(&a->third, &b->third);
}
int slice_types_ty_arm_binding_source_triple_compare(const struct slice_types_ty_arm_binding_source_triple *a, const struct slice_types_ty_arm_binding_source_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = types_ty_compare(&a->second, &b->second);
    return order ? order : arm_binding_source_compare(&a->third, &b->third);
}
struct media_literal_option media_literal_option_clone(struct media_literal_option x) {
    struct media_literal_option copy = x;
    if (copy.some) copy.value = media_literal_clone(copy.value);
    return copy;
}
bool media_literal_option_equal(struct media_literal_option a, struct media_literal_option b) {
    return a.some == b.some && (!a.some || media_literal_equal(a.value, b.value));
}
int media_literal_option_compare(struct media_literal_option a, struct media_literal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return media_literal_compare(a.value, b.value);
}
struct slice_menu_rows_kind_map slice_menu_rows_kind_map_clone(struct slice_menu_rows_kind_map x) {
    struct slice_menu_rows_kind_map copy = COPY(x);
    return copy;
}
bool slice_menu_rows_kind_map_equal(struct slice_menu_rows_kind_map a, struct slice_menu_rows_kind_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int slice_menu_rows_kind_map_compare(struct slice_menu_rows_kind_map a, struct slice_menu_rows_kind_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_menus_row_ref_list lower_menus_row_ref_list_clone(struct lower_menus_row_ref_list x) {
    struct lower_menus_row_ref_list copy = COPY(x);
    return copy;
}
bool lower_menus_row_ref_list_equal(struct lower_menus_row_ref_list a, struct lower_menus_row_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && lower_menus_row_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int lower_menus_row_ref_list_compare(struct lower_menus_row_ref_list a, struct lower_menus_row_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : lower_menus_row_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_menus_row_list lower_menus_row_list_clone(struct lower_menus_row_list x) {
    struct lower_menus_row_list copy = COPY(x);
    EACH (item, copy) *item = lower_menus_row_clone(item);
    return copy;
}
bool lower_menus_row_list_equal(struct lower_menus_row_list a, struct lower_menus_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_menus_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_menus_row_list_compare(struct lower_menus_row_list a, struct lower_menus_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_menus_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_pair_list_var_tokens_tokens_pair slice_slice_pair_list_var_tokens_tokens_pair_clone(const struct slice_slice_pair_list_var_tokens_tokens_pair *x) {
    struct slice_slice_pair_list_var_tokens_tokens_pair copy = *x;
    copy.first = slice_slice_pair_list_clone(copy.first);
    copy.second = var_tokens_tokens_clone(&copy.second);
    return copy;
}
bool slice_slice_pair_list_var_tokens_tokens_pair_equal(const struct slice_slice_pair_list_var_tokens_tokens_pair *a, const struct slice_slice_pair_list_var_tokens_tokens_pair *b) {
    return slice_slice_pair_list_equal(a->first, b->first) && var_tokens_tokens_equal(&a->second, &b->second);
}
int slice_slice_pair_list_var_tokens_tokens_pair_compare(const struct slice_slice_pair_list_var_tokens_tokens_pair *a, const struct slice_slice_pair_list_var_tokens_tokens_pair *b) {
    int order = slice_slice_pair_list_compare(a->first, b->first);
    return order ? order : var_tokens_tokens_compare(&a->second, &b->second);
}
struct motion_site_list motion_site_list_clone(struct motion_site_list x) {
    struct motion_site_list copy = COPY(x);
    EACH (item, copy) *item = motion_site_clone(item);
    return copy;
}
bool motion_site_list_equal(struct motion_site_list a, struct motion_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(motion_site_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int motion_site_list_compare(struct motion_site_list a, struct motion_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = motion_site_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tag_option tag_option_clone(struct tag_option x) {
    struct tag_option copy = x;
    if (copy.some) copy.value = tag_clone(&copy.value);
    return copy;
}
bool tag_option_equal(struct tag_option a, struct tag_option b) {
    return a.some == b.some && (!a.some || tag_equal(&a.value, &b.value));
}
int tag_option_compare(struct tag_option a, struct tag_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tag_compare(&a.value, &b.value);
}
struct declared_view_option declared_view_option_clone(struct declared_view_option x) {
    struct declared_view_option copy = x;
    if (copy.some) copy.value = declared_view_clone(&copy.value);
    return copy;
}
bool declared_view_option_equal(struct declared_view_option a, struct declared_view_option b) {
    return a.some == b.some && (!a.some || declared_view_equal(&a.value, &b.value));
}
int declared_view_option_compare(struct declared_view_option a, struct declared_view_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return declared_view_compare(&a.value, &b.value);
}
struct owned_list owned_list_clone(struct owned_list x) {
    struct owned_list copy = COPY(x);
    return copy;
}
bool owned_list_equal(struct owned_list a, struct owned_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(owned_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int owned_list_compare(struct owned_list a, struct owned_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = owned_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct param_token_list_lower_error_list_pair param_token_list_lower_error_list_pair_clone(const struct param_token_list_lower_error_list_pair *x) {
    struct param_token_list_lower_error_list_pair copy = *x;
    copy.first = param_token_list_clone(copy.first);
    copy.second = lower_error_list_clone(copy.second);
    return copy;
}
bool param_token_list_lower_error_list_pair_equal(const struct param_token_list_lower_error_list_pair *a, const struct param_token_list_lower_error_list_pair *b) {
    return param_token_list_equal(a->first, b->first) && lower_error_list_equal(a->second, b->second);
}
int param_token_list_lower_error_list_pair_compare(const struct param_token_list_lower_error_list_pair *a, const struct param_token_list_lower_error_list_pair *b) {
    int order = param_token_list_compare(a->first, b->first);
    return order ? order : lower_error_list_compare(a->second, b->second);
}
struct lower_error_list_size_list_pair lower_error_list_size_list_pair_clone(const struct lower_error_list_size_list_pair *x) {
    struct lower_error_list_size_list_pair copy = *x;
    copy.first = lower_error_list_clone(copy.first);
    copy.second = size_list_clone(copy.second);
    return copy;
}
bool lower_error_list_size_list_pair_equal(const struct lower_error_list_size_list_pair *a, const struct lower_error_list_size_list_pair *b) {
    return lower_error_list_equal(a->first, b->first) && size_list_equal(a->second, b->second);
}
int lower_error_list_size_list_pair_compare(const struct lower_error_list_size_list_pair *a, const struct lower_error_list_size_list_pair *b) {
    int order = lower_error_list_compare(a->first, b->first);
    return order ? order : size_list_compare(a->second, b->second);
}
struct plurals_test_slice_pair plurals_test_slice_pair_clone(const struct plurals_test_slice_pair *x) {
    struct plurals_test_slice_pair copy = *x;
    copy.first = plurals_test_clone(&copy.first);
    return copy;
}
bool plurals_test_slice_pair_equal(const struct plurals_test_slice_pair *a, const struct plurals_test_slice_pair *b) {
    return plurals_test_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int plurals_test_slice_pair_compare(const struct plurals_test_slice_pair *a, const struct plurals_test_slice_pair *b) {
    int order = plurals_test_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct plurals_choice_option plurals_choice_option_clone(struct plurals_choice_option x) {
    struct plurals_choice_option copy = x;
    if (copy.some) copy.value = plurals_choice_clone(&copy.value);
    return copy;
}
bool plurals_choice_option_equal(struct plurals_choice_option a, struct plurals_choice_option b) {
    return a.some == b.some && (!a.some || plurals_choice_equal(&a.value, &b.value));
}
int plurals_choice_option_compare(struct plurals_choice_option a, struct plurals_choice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return plurals_choice_compare(&a.value, &b.value);
}
struct plurals_test_slice_pair_list_slice_list_pair plurals_test_slice_pair_list_slice_list_pair_clone(const struct plurals_test_slice_pair_list_slice_list_pair *x) {
    struct plurals_test_slice_pair_list_slice_list_pair copy = *x;
    copy.first = plurals_test_slice_pair_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool plurals_test_slice_pair_list_slice_list_pair_equal(const struct plurals_test_slice_pair_list_slice_list_pair *a, const struct plurals_test_slice_pair_list_slice_list_pair *b) {
    return plurals_test_slice_pair_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second);
}
int plurals_test_slice_pair_list_slice_list_pair_compare(const struct plurals_test_slice_pair_list_slice_list_pair *a, const struct plurals_test_slice_pair_list_slice_list_pair *b) {
    int order = plurals_test_slice_pair_list_compare(a->first, b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct attr_target_option attr_target_option_clone(struct attr_target_option x) {
    struct attr_target_option copy = x;
    if (copy.some) copy.value = attr_target_clone(&copy.value);
    return copy;
}
bool attr_target_option_equal(struct attr_target_option a, struct attr_target_option b) {
    return a.some == b.some && (!a.some || attr_target_equal(&a.value, &b.value));
}
int attr_target_option_compare(struct attr_target_option a, struct attr_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return attr_target_compare(&a.value, &b.value);
}
struct slice_slice_attr_target_triple_list slice_slice_attr_target_triple_list_clone(struct slice_slice_attr_target_triple_list x) {
    struct slice_slice_attr_target_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_attr_target_triple_clone(item);
    return copy;
}
bool slice_slice_attr_target_triple_list_equal(struct slice_slice_attr_target_triple_list a, struct slice_slice_attr_target_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_attr_target_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_attr_target_triple_list_compare(struct slice_slice_attr_target_triple_list a, struct slice_slice_attr_target_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_attr_target_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_attr_target_triple slice_slice_attr_target_triple_clone(const struct slice_slice_attr_target_triple *x) {
    struct slice_slice_attr_target_triple copy = *x;
    copy.third = attr_target_clone(&copy.third);
    return copy;
}
bool slice_slice_attr_target_triple_equal(const struct slice_slice_attr_target_triple *a, const struct slice_slice_attr_target_triple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && attr_target_equal(&a->third, &b->third);
}
int slice_slice_attr_target_triple_compare(const struct slice_slice_attr_target_triple *a, const struct slice_slice_attr_target_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : attr_target_compare(&a->third, &b->third);
}
struct ast_node_ref_keyframes_limit_option_pair_list ast_node_ref_keyframes_limit_option_pair_list_clone(struct ast_node_ref_keyframes_limit_option_pair_list x) {
    struct ast_node_ref_keyframes_limit_option_pair_list copy = COPY(x);
    return copy;
}
bool ast_node_ref_keyframes_limit_option_pair_list_equal(struct ast_node_ref_keyframes_limit_option_pair_list a, struct ast_node_ref_keyframes_limit_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_ref_keyframes_limit_option_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int ast_node_ref_keyframes_limit_option_pair_list_compare(struct ast_node_ref_keyframes_limit_option_pair_list a, struct ast_node_ref_keyframes_limit_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_ref_keyframes_limit_option_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_ref_keyframes_limit_option_pair ast_node_ref_keyframes_limit_option_pair_clone(struct ast_node_ref_keyframes_limit_option_pair x) {
    return x;
}
bool ast_node_ref_keyframes_limit_option_pair_equal(struct ast_node_ref_keyframes_limit_option_pair a, struct ast_node_ref_keyframes_limit_option_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_node_equal(a.first, b.first))) && keyframes_limit_option_equal(a.second, b.second);
}
int ast_node_ref_keyframes_limit_option_pair_compare(struct ast_node_ref_keyframes_limit_option_pair a, struct ast_node_ref_keyframes_limit_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_node_compare(a.first, b.first));
    return order ? order : keyframes_limit_option_compare(a.second, b.second);
}
struct parts_option parts_option_clone(struct parts_option x) {
    struct parts_option copy = x;
    if (copy.some) copy.value = parts_clone(&copy.value);
    return copy;
}
bool parts_option_equal(struct parts_option a, struct parts_option b) {
    return a.some == b.some && (!a.some || parts_equal(&a.value, &b.value));
}
int parts_option_compare(struct parts_option a, struct parts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return parts_compare(&a.value, &b.value);
}
struct value_admission_option value_admission_option_clone(struct value_admission_option x) {
    return x;
}
bool value_admission_option_equal(struct value_admission_option a, struct value_admission_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int value_admission_option_compare(struct value_admission_option a, struct value_admission_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct u64_option_remedy_u64_option_list_triple u64_option_remedy_u64_option_list_triple_clone(const struct u64_option_remedy_u64_option_list_triple *x) {
    struct u64_option_remedy_u64_option_list_triple copy = *x;
    copy.third = u64_option_list_clone(copy.third);
    return copy;
}
bool u64_option_remedy_u64_option_list_triple_equal(const struct u64_option_remedy_u64_option_list_triple *a, const struct u64_option_remedy_u64_option_list_triple *b) {
    return u64_option_equal(a->first, b->first) && a->second == b->second && u64_option_list_equal(a->third, b->third);
}
int u64_option_remedy_u64_option_list_triple_compare(const struct u64_option_remedy_u64_option_list_triple *a, const struct u64_option_remedy_u64_option_list_triple *b) {
    int order = u64_option_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : u64_option_list_compare(a->third, b->third);
}
struct inputs_node_list inputs_node_list_clone(struct inputs_node_list x) {
    struct inputs_node_list copy = COPY(x);
    return copy;
}
bool inputs_node_list_equal(struct inputs_node_list a, struct inputs_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(inputs_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int inputs_node_list_compare(struct inputs_node_list a, struct inputs_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = inputs_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_remedy_pair u64_remedy_pair_clone(struct u64_remedy_pair x) {
    return x;
}
bool u64_remedy_pair_equal(struct u64_remedy_pair a, struct u64_remedy_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u64_remedy_pair_compare(struct u64_remedy_pair a, struct u64_remedy_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_remedy_pair_x3 u64_remedy_pair_x3_clone(const struct u64_remedy_pair_x3 *x) {
    return *x;
}
bool u64_remedy_pair_x3_equal(const struct u64_remedy_pair_x3 *a, const struct u64_remedy_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(u64_remedy_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int u64_remedy_pair_x3_compare(const struct u64_remedy_pair_x3 *a, const struct u64_remedy_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = u64_remedy_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct types_checked_ref_sites_ref_pair types_checked_ref_sites_ref_pair_clone(struct types_checked_ref_sites_ref_pair x) {
    return x;
}
bool types_checked_ref_sites_ref_pair_equal(struct types_checked_ref_sites_ref_pair a, struct types_checked_ref_sites_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && types_checked_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && sites_equal(a.second, b.second)));
}
int types_checked_ref_sites_ref_pair_compare(struct types_checked_ref_sites_ref_pair a, struct types_checked_ref_sites_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : types_checked_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : sites_compare(a.second, b.second));
}
struct termination_input_list termination_input_list_clone(struct termination_input_list x) {
    struct termination_input_list copy = COPY(x);
    return copy;
}
bool termination_input_list_equal(struct termination_input_list a, struct termination_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(termination_input_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int termination_input_list_compare(struct termination_input_list a, struct termination_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = termination_input_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct profiled_list profiled_list_clone(struct profiled_list x) {
    struct profiled_list copy = COPY(x);
    return copy;
}
bool profiled_list_equal(struct profiled_list a, struct profiled_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(profiled_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int profiled_list_compare(struct profiled_list a, struct profiled_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = profiled_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct theme_entry_list_theme_scope_pair theme_entry_list_theme_scope_pair_clone(const struct theme_entry_list_theme_scope_pair *x) {
    struct theme_entry_list_theme_scope_pair copy = *x;
    copy.first = theme_entry_list_clone(copy.first);
    copy.second = theme_scope_clone(&copy.second);
    return copy;
}
bool theme_entry_list_theme_scope_pair_equal(const struct theme_entry_list_theme_scope_pair *a, const struct theme_entry_list_theme_scope_pair *b) {
    return theme_entry_list_equal(a->first, b->first) && theme_scope_equal(&a->second, &b->second);
}
int theme_entry_list_theme_scope_pair_compare(const struct theme_entry_list_theme_scope_pair *a, const struct theme_entry_list_theme_scope_pair *b) {
    int order = theme_entry_list_compare(a->first, b->first);
    return order ? order : theme_scope_compare(&a->second, &b->second);
}
struct design_option_lower_error_list_pair design_option_lower_error_list_pair_clone(const struct design_option_lower_error_list_pair *x) {
    struct design_option_lower_error_list_pair copy = *x;
    copy.first = design_option_clone(copy.first);
    copy.second = lower_error_list_clone(copy.second);
    return copy;
}
bool design_option_lower_error_list_pair_equal(const struct design_option_lower_error_list_pair *a, const struct design_option_lower_error_list_pair *b) {
    return design_option_equal(a->first, b->first) && lower_error_list_equal(a->second, b->second);
}
int design_option_lower_error_list_pair_compare(const struct design_option_lower_error_list_pair *a, const struct design_option_lower_error_list_pair *b) {
    int order = design_option_compare(a->first, b->first);
    return order ? order : lower_error_list_compare(a->second, b->second);
}
struct values_bound_list values_bound_list_clone(struct values_bound_list x) {
    struct values_bound_list copy = COPY(x);
    EACH (item, copy) *item = values_bound_clone(item);
    return copy;
}
bool values_bound_list_equal(struct values_bound_list a, struct values_bound_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(values_bound_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int values_bound_list_compare(struct values_bound_list a, struct values_bound_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = values_bound_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_list bindings_name_list_clone(struct bindings_name_list x) {
    struct bindings_name_list copy = COPY(x);
    return copy;
}
bool bindings_name_list_equal(struct bindings_name_list a, struct bindings_name_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int bindings_name_list_compare(struct bindings_name_list a, struct bindings_name_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bindings_name_option bindings_name_option_clone(struct bindings_name_option x) {
    return x;
}
bool bindings_name_option_equal(struct bindings_name_option a, struct bindings_name_option b) {
    return a.some == b.some && (!a.some || bindings_name_equal(&a.value, &b.value));
}
int bindings_name_option_compare(struct bindings_name_option a, struct bindings_name_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bindings_name_compare(&a.value, &b.value);
}
struct bindings_name_slice_slice_map_map bindings_name_slice_slice_map_map_clone(struct bindings_name_slice_slice_map_map x) {
    struct bindings_name_slice_slice_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_map_clone(item->value);
    }
    return copy;
}
bool bindings_name_slice_slice_map_map_equal(struct bindings_name_slice_slice_map_map a, struct bindings_name_slice_slice_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(bindings_name_equal(&a.at[i].key, &b.at[i].key) && slice_slice_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int bindings_name_slice_slice_map_map_compare(struct bindings_name_slice_slice_map_map a, struct bindings_name_slice_slice_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = bindings_name_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_slice_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct expr_rewritten_pair expr_rewritten_pair_clone(const struct expr_rewritten_pair *x) {
    struct expr_rewritten_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = rewritten_clone(&copy.second);
    return copy;
}
bool expr_rewritten_pair_equal(const struct expr_rewritten_pair *a, const struct expr_rewritten_pair *b) {
    return expr_equal(&a->first, &b->first) && rewritten_equal(&a->second, &b->second);
}
int expr_rewritten_pair_compare(const struct expr_rewritten_pair *a, const struct expr_rewritten_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : rewritten_compare(&a->second, &b->second);
}
struct expr_rewritten_pair_option expr_rewritten_pair_option_clone(struct expr_rewritten_pair_option x) {
    struct expr_rewritten_pair_option copy = x;
    if (copy.some) copy.value = expr_rewritten_pair_clone(&copy.value);
    return copy;
}
bool expr_rewritten_pair_option_equal(struct expr_rewritten_pair_option a, struct expr_rewritten_pair_option b) {
    return a.some == b.some && (!a.some || expr_rewritten_pair_equal(&a.value, &b.value));
}
int expr_rewritten_pair_option_compare(struct expr_rewritten_pair_option a, struct expr_rewritten_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_rewritten_pair_compare(&a.value, &b.value);
}
struct var_tokens_why_slice_syntax_span_triple var_tokens_why_slice_syntax_span_triple_clone(const struct var_tokens_why_slice_syntax_span_triple *x) {
    return *x;
}
bool var_tokens_why_slice_syntax_span_triple_equal(const struct var_tokens_why_slice_syntax_span_triple *a, const struct var_tokens_why_slice_syntax_span_triple *b) {
    return var_tokens_why_equal(&a->first, &b->first) && slice_equal(a->second, b->second) && syntax_span_equal(a->third, b->third);
}
int var_tokens_why_slice_syntax_span_triple_compare(const struct var_tokens_why_slice_syntax_span_triple *a, const struct var_tokens_why_slice_syntax_span_triple *b) {
    int order = var_tokens_why_compare(&a->first, &b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : syntax_span_compare(a->third, b->third);
}
struct var_tokens_why_slice_syntax_span_triple_option var_tokens_why_slice_syntax_span_triple_option_clone(struct var_tokens_why_slice_syntax_span_triple_option x) {
    return x;
}
bool var_tokens_why_slice_syntax_span_triple_option_equal(struct var_tokens_why_slice_syntax_span_triple_option a, struct var_tokens_why_slice_syntax_span_triple_option b) {
    return a.some == b.some && (!a.some || var_tokens_why_slice_syntax_span_triple_equal(&a.value, &b.value));
}
int var_tokens_why_slice_syntax_span_triple_option_compare(struct var_tokens_why_slice_syntax_span_triple_option a, struct var_tokens_why_slice_syntax_span_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return var_tokens_why_slice_syntax_span_triple_compare(&a.value, &b.value);
}
struct var_tokens_found_list var_tokens_found_list_clone(struct var_tokens_found_list x) {
    struct var_tokens_found_list copy = COPY(x);
    return copy;
}
bool var_tokens_found_list_equal(struct var_tokens_found_list a, struct var_tokens_found_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(var_tokens_found_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int var_tokens_found_list_compare(struct var_tokens_found_list a, struct var_tokens_found_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = var_tokens_found_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_attr_target_pair_list slice_attr_target_pair_list_clone(struct slice_attr_target_pair_list x) {
    struct slice_attr_target_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_attr_target_pair_clone(item);
    return copy;
}
bool slice_attr_target_pair_list_equal(struct slice_attr_target_pair_list a, struct slice_attr_target_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_attr_target_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_attr_target_pair_list_compare(struct slice_attr_target_pair_list a, struct slice_attr_target_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_attr_target_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_attr_target_pair slice_attr_target_pair_clone(const struct slice_attr_target_pair *x) {
    struct slice_attr_target_pair copy = *x;
    copy.second = attr_target_clone(&copy.second);
    return copy;
}
bool slice_attr_target_pair_equal(const struct slice_attr_target_pair *a, const struct slice_attr_target_pair *b) {
    return slice_equal(a->first, b->first) && attr_target_equal(&a->second, &b->second);
}
int slice_attr_target_pair_compare(const struct slice_attr_target_pair *a, const struct slice_attr_target_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : attr_target_compare(&a->second, &b->second);
}
struct style_host_list style_host_list_clone(struct style_host_list x) {
    struct style_host_list copy = COPY(x);
    return copy;
}
bool style_host_list_equal(struct style_host_list a, struct style_host_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_host_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_host_list_compare(struct style_host_list a, struct style_host_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_host_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_lower_stale_answer_value_pair_list slice_lower_stale_answer_value_pair_list_clone(struct slice_lower_stale_answer_value_pair_list x) {
    struct slice_lower_stale_answer_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_lower_stale_answer_value_pair_clone(item);
    return copy;
}
bool slice_lower_stale_answer_value_pair_list_equal(struct slice_lower_stale_answer_value_pair_list a, struct slice_lower_stale_answer_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_lower_stale_answer_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_lower_stale_answer_value_pair_list_compare(struct slice_lower_stale_answer_value_pair_list a, struct slice_lower_stale_answer_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_lower_stale_answer_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_lower_stale_answer_value_pair slice_lower_stale_answer_value_pair_clone(const struct slice_lower_stale_answer_value_pair *x) {
    struct slice_lower_stale_answer_value_pair copy = *x;
    copy.second = lower_stale_answer_value_clone(&copy.second);
    return copy;
}
bool slice_lower_stale_answer_value_pair_equal(const struct slice_lower_stale_answer_value_pair *a, const struct slice_lower_stale_answer_value_pair *b) {
    return slice_equal(a->first, b->first) && lower_stale_answer_value_equal(&a->second, &b->second);
}
int slice_lower_stale_answer_value_pair_compare(const struct slice_lower_stale_answer_value_pair *a, const struct slice_lower_stale_answer_value_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : lower_stale_answer_value_compare(&a->second, &b->second);
}
struct slice_clock_call_list_map slice_clock_call_list_map_clone(struct slice_clock_call_list_map x) {
    struct slice_clock_call_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = clock_call_list_clone(item->value);
    }
    return copy;
}
bool slice_clock_call_list_map_equal(struct slice_clock_call_list_map a, struct slice_clock_call_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && clock_call_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_clock_call_list_map_compare(struct slice_clock_call_list_map a, struct slice_clock_call_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = clock_call_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct clock_call_list clock_call_list_clone(struct clock_call_list x) {
    struct clock_call_list copy = COPY(x);
    EACH (item, copy) *item = clock_call_clone(item);
    return copy;
}
bool clock_call_list_equal(struct clock_call_list a, struct clock_call_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(clock_call_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int clock_call_list_compare(struct clock_call_list a, struct clock_call_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = clock_call_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_action_ref_clock_call_list_pair_list ast_action_ref_clock_call_list_pair_list_clone(struct ast_action_ref_clock_call_list_pair_list x) {
    struct ast_action_ref_clock_call_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_action_ref_clock_call_list_pair_clone(item);
    return copy;
}
bool ast_action_ref_clock_call_list_pair_list_equal(struct ast_action_ref_clock_call_list_pair_list a, struct ast_action_ref_clock_call_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_action_ref_clock_call_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_action_ref_clock_call_list_pair_list_compare(struct ast_action_ref_clock_call_list_pair_list a, struct ast_action_ref_clock_call_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_action_ref_clock_call_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_action_ref_clock_call_list_pair ast_action_ref_clock_call_list_pair_clone(const struct ast_action_ref_clock_call_list_pair *x) {
    struct ast_action_ref_clock_call_list_pair copy = *x;
    copy.second = clock_call_list_clone(copy.second);
    return copy;
}
bool ast_action_ref_clock_call_list_pair_equal(const struct ast_action_ref_clock_call_list_pair *a, const struct ast_action_ref_clock_call_list_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_action_equal(a->first, b->first))) && clock_call_list_equal(a->second, b->second);
}
int ast_action_ref_clock_call_list_pair_compare(const struct ast_action_ref_clock_call_list_pair *a, const struct ast_action_ref_clock_call_list_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_action_compare(a->first, b->first));
    return order ? order : clock_call_list_compare(a->second, b->second);
}
struct miswiring_name_ast_node_ref_pair_list miswiring_name_ast_node_ref_pair_list_clone(struct miswiring_name_ast_node_ref_pair_list x) {
    struct miswiring_name_ast_node_ref_pair_list copy = COPY(x);
    EACH (item, copy) *item = miswiring_name_ast_node_ref_pair_clone(item);
    return copy;
}
bool miswiring_name_ast_node_ref_pair_list_equal(struct miswiring_name_ast_node_ref_pair_list a, struct miswiring_name_ast_node_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(miswiring_name_ast_node_ref_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int miswiring_name_ast_node_ref_pair_list_compare(struct miswiring_name_ast_node_ref_pair_list a, struct miswiring_name_ast_node_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = miswiring_name_ast_node_ref_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct miswiring_name_ast_node_ref_pair miswiring_name_ast_node_ref_pair_clone(const struct miswiring_name_ast_node_ref_pair *x) {
    struct miswiring_name_ast_node_ref_pair copy = *x;
    copy.first = miswiring_name_clone(&copy.first);
    return copy;
}
bool miswiring_name_ast_node_ref_pair_equal(const struct miswiring_name_ast_node_ref_pair *a, const struct miswiring_name_ast_node_ref_pair *b) {
    return miswiring_name_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && ast_node_equal(a->second, b->second)));
}
int miswiring_name_ast_node_ref_pair_compare(const struct miswiring_name_ast_node_ref_pair *a, const struct miswiring_name_ast_node_ref_pair *b) {
    int order = miswiring_name_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : ast_node_compare(a->second, b->second));
}
struct lower_error_syntax_span_list_pair_list lower_error_syntax_span_list_pair_list_clone(struct lower_error_syntax_span_list_pair_list x) {
    struct lower_error_syntax_span_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = lower_error_syntax_span_list_pair_clone(item);
    return copy;
}
bool lower_error_syntax_span_list_pair_list_equal(struct lower_error_syntax_span_list_pair_list a, struct lower_error_syntax_span_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_error_syntax_span_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_error_syntax_span_list_pair_list_compare(struct lower_error_syntax_span_list_pair_list a, struct lower_error_syntax_span_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_error_syntax_span_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_error_list_lower_error_syntax_span_list_pair_list_pair lower_error_list_lower_error_syntax_span_list_pair_list_pair_clone(const struct lower_error_list_lower_error_syntax_span_list_pair_list_pair *x) {
    struct lower_error_list_lower_error_syntax_span_list_pair_list_pair copy = *x;
    copy.first = lower_error_list_clone(copy.first);
    copy.second = lower_error_syntax_span_list_pair_list_clone(copy.second);
    return copy;
}
bool lower_error_list_lower_error_syntax_span_list_pair_list_pair_equal(const struct lower_error_list_lower_error_syntax_span_list_pair_list_pair *a, const struct lower_error_list_lower_error_syntax_span_list_pair_list_pair *b) {
    return lower_error_list_equal(a->first, b->first) && lower_error_syntax_span_list_pair_list_equal(a->second, b->second);
}
int lower_error_list_lower_error_syntax_span_list_pair_list_pair_compare(const struct lower_error_list_lower_error_syntax_span_list_pair_list_pair *a, const struct lower_error_list_lower_error_syntax_span_list_pair_list_pair *b) {
    int order = lower_error_list_compare(a->first, b->first);
    return order ? order : lower_error_syntax_span_list_pair_list_compare(a->second, b->second);
}
struct lower_error_syntax_span_list_pair lower_error_syntax_span_list_pair_clone(const struct lower_error_syntax_span_list_pair *x) {
    struct lower_error_syntax_span_list_pair copy = *x;
    copy.second = syntax_span_list_clone(copy.second);
    return copy;
}
bool lower_error_syntax_span_list_pair_equal(const struct lower_error_syntax_span_list_pair *a, const struct lower_error_syntax_span_list_pair *b) {
    return lower_error_equal(&a->first, &b->first) && syntax_span_list_equal(a->second, b->second);
}
int lower_error_syntax_span_list_pair_compare(const struct lower_error_syntax_span_list_pair *a, const struct lower_error_syntax_span_list_pair *b) {
    int order = lower_error_compare(&a->first, &b->first);
    return order ? order : syntax_span_list_compare(a->second, b->second);
}
struct asks_option asks_option_clone(struct asks_option x) {
    return x;
}
bool asks_option_equal(struct asks_option a, struct asks_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int asks_option_compare(struct asks_option a, struct asks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct sounds_piece_list sounds_piece_list_clone(struct sounds_piece_list x) {
    struct sounds_piece_list copy = COPY(x);
    return copy;
}
bool sounds_piece_list_equal(struct sounds_piece_list a, struct sounds_piece_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sounds_piece_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sounds_piece_list_compare(struct sounds_piece_list a, struct sounds_piece_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sounds_piece_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct says_option says_option_clone(struct says_option x) {
    struct says_option copy = x;
    if (copy.some) copy.value = says_clone(&copy.value);
    return copy;
}
bool says_option_equal(struct says_option a, struct says_option b) {
    return a.some == b.some && (!a.some || says_equal(&a.value, &b.value));
}
int says_option_compare(struct says_option a, struct says_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return says_compare(&a.value, &b.value);
}
struct transform_drag_element_list transform_drag_element_list_clone(struct transform_drag_element_list x) {
    struct transform_drag_element_list copy = COPY(x);
    EACH (item, copy) *item = transform_drag_element_clone(item);
    return copy;
}
bool transform_drag_element_list_equal(struct transform_drag_element_list a, struct transform_drag_element_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(transform_drag_element_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int transform_drag_element_list_compare(struct transform_drag_element_list a, struct transform_drag_element_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = transform_drag_element_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resolved_attrs_option resolved_attrs_option_clone(struct resolved_attrs_option x) {
    struct resolved_attrs_option copy = x;
    if (copy.some) copy.value = resolved_attrs_clone(&copy.value);
    return copy;
}
bool resolved_attrs_option_equal(struct resolved_attrs_option a, struct resolved_attrs_option b) {
    return a.some == b.some && (!a.some || resolved_attrs_equal(&a.value, &b.value));
}
int resolved_attrs_option_compare(struct resolved_attrs_option a, struct resolved_attrs_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return resolved_attrs_compare(&a.value, &b.value);
}
struct warnings_site_list warnings_site_list_clone(struct warnings_site_list x) {
    struct warnings_site_list copy = COPY(x);
    EACH (item, copy) *item = warnings_site_clone(item);
    return copy;
}
bool warnings_site_list_equal(struct warnings_site_list a, struct warnings_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(warnings_site_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int warnings_site_list_compare(struct warnings_site_list a, struct warnings_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = warnings_site_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_option_icons_target_list_pair slice_option_icons_target_list_pair_clone(const struct slice_option_icons_target_list_pair *x) {
    struct slice_option_icons_target_list_pair copy = *x;
    copy.second = icons_target_list_clone(copy.second);
    return copy;
}
bool slice_option_icons_target_list_pair_equal(const struct slice_option_icons_target_list_pair *a, const struct slice_option_icons_target_list_pair *b) {
    return slice_option_equal(a->first, b->first) && icons_target_list_equal(a->second, b->second);
}
int slice_option_icons_target_list_pair_compare(const struct slice_option_icons_target_list_pair *a, const struct slice_option_icons_target_list_pair *b) {
    int order = slice_option_compare(a->first, b->first);
    return order ? order : icons_target_list_compare(a->second, b->second);
}
struct state_target_option_bool_pair state_target_option_bool_pair_clone(struct state_target_option_bool_pair x) {
    return x;
}
bool state_target_option_bool_pair_equal(struct state_target_option_bool_pair a, struct state_target_option_bool_pair b) {
    return state_target_option_equal(a.first, b.first) && a.second == b.second;
}
int state_target_option_bool_pair_compare(struct state_target_option_bool_pair a, struct state_target_option_bool_pair b) {
    int order = state_target_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct miswiring_name_option miswiring_name_option_clone(struct miswiring_name_option x) {
    struct miswiring_name_option copy = x;
    if (copy.some) copy.value = miswiring_name_clone(&copy.value);
    return copy;
}
bool miswiring_name_option_equal(struct miswiring_name_option a, struct miswiring_name_option b) {
    return a.some == b.some && (!a.some || miswiring_name_equal(&a.value, &b.value));
}
int miswiring_name_option_compare(struct miswiring_name_option a, struct miswiring_name_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return miswiring_name_compare(&a.value, &b.value);
}
struct miswiring_name_list miswiring_name_list_clone(struct miswiring_name_list x) {
    struct miswiring_name_list copy = COPY(x);
    EACH (item, copy) *item = miswiring_name_clone(item);
    return copy;
}
bool miswiring_name_list_equal(struct miswiring_name_list a, struct miswiring_name_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(miswiring_name_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int miswiring_name_list_compare(struct miswiring_name_list a, struct miswiring_name_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = miswiring_name_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct miswiring_name_list_bool_pair miswiring_name_list_bool_pair_clone(const struct miswiring_name_list_bool_pair *x) {
    struct miswiring_name_list_bool_pair copy = *x;
    copy.first = miswiring_name_list_clone(copy.first);
    return copy;
}
bool miswiring_name_list_bool_pair_equal(const struct miswiring_name_list_bool_pair *a, const struct miswiring_name_list_bool_pair *b) {
    return miswiring_name_list_equal(a->first, b->first) && a->second == b->second;
}
int miswiring_name_list_bool_pair_compare(const struct miswiring_name_list_bool_pair *a, const struct miswiring_name_list_bool_pair *b) {
    int order = miswiring_name_list_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct number_arm_option number_arm_option_clone(struct number_arm_option x) {
    return x;
}
bool number_arm_option_equal(struct number_arm_option a, struct number_arm_option b) {
    return a.some == b.some && (!a.some || number_arm_equal(&a.value, &b.value));
}
int number_arm_option_compare(struct number_arm_option a, struct number_arm_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return number_arm_compare(&a.value, &b.value);
}
struct lower_control_roles_rows_list lower_control_roles_rows_list_clone(struct lower_control_roles_rows_list x) {
    struct lower_control_roles_rows_list copy = COPY(x);
    EACH (item, copy) *item = lower_control_roles_rows_clone(item);
    return copy;
}
bool lower_control_roles_rows_list_equal(struct lower_control_roles_rows_list a, struct lower_control_roles_rows_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lower_control_roles_rows_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lower_control_roles_rows_list_compare(struct lower_control_roles_rows_list a, struct lower_control_roles_rows_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lower_control_roles_rows_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct coverage_kind_u64_pair coverage_kind_u64_pair_clone(struct coverage_kind_u64_pair x) {
    return x;
}
bool coverage_kind_u64_pair_equal(struct coverage_kind_u64_pair a, struct coverage_kind_u64_pair b) {
    return a.first == b.first && a.second == b.second;
}
int coverage_kind_u64_pair_compare(struct coverage_kind_u64_pair a, struct coverage_kind_u64_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct menu_rows_parent_option_slice_option_pair menu_rows_parent_option_slice_option_pair_clone(const struct menu_rows_parent_option_slice_option_pair *x) {
    return *x;
}
bool menu_rows_parent_option_slice_option_pair_equal(const struct menu_rows_parent_option_slice_option_pair *a, const struct menu_rows_parent_option_slice_option_pair *b) {
    return menu_rows_parent_option_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int menu_rows_parent_option_slice_option_pair_compare(const struct menu_rows_parent_option_slice_option_pair *a, const struct menu_rows_parent_option_slice_option_pair *b) {
    int order = menu_rows_parent_option_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct u32_slice_call_pair_shared_pair_set u32_slice_call_pair_shared_pair_set_clone(struct u32_slice_call_pair_shared_pair_set x) {
    struct u32_slice_call_pair_shared_pair_set copy = COPY(x);
    EACH (item, copy) *item = u32_slice_call_pair_shared_pair_clone((*item));
    return copy;
}
bool u32_slice_call_pair_shared_pair_set_equal(struct u32_slice_call_pair_shared_pair_set a, struct u32_slice_call_pair_shared_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_slice_call_pair_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_slice_call_pair_shared_pair_set_compare(struct u32_slice_call_pair_shared_pair_set a, struct u32_slice_call_pair_shared_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_slice_call_pair_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lower_error_u32_slice_call_pair_shared_pair_set_pair lower_error_u32_slice_call_pair_shared_pair_set_pair_clone(const struct lower_error_u32_slice_call_pair_shared_pair_set_pair *x) {
    struct lower_error_u32_slice_call_pair_shared_pair_set_pair copy = *x;
    copy.second = u32_slice_call_pair_shared_pair_set_clone(copy.second);
    return copy;
}
bool lower_error_u32_slice_call_pair_shared_pair_set_pair_equal(const struct lower_error_u32_slice_call_pair_shared_pair_set_pair *a, const struct lower_error_u32_slice_call_pair_shared_pair_set_pair *b) {
    return lower_error_equal(&a->first, &b->first) && u32_slice_call_pair_shared_pair_set_equal(a->second, b->second);
}
int lower_error_u32_slice_call_pair_shared_pair_set_pair_compare(const struct lower_error_u32_slice_call_pair_shared_pair_set_pair *a, const struct lower_error_u32_slice_call_pair_shared_pair_set_pair *b) {
    int order = lower_error_compare(&a->first, &b->first);
    return order ? order : u32_slice_call_pair_shared_pair_set_compare(a->second, b->second);
}
struct u32_slice_call_pair_shared_pair u32_slice_call_pair_shared_pair_clone(struct u32_slice_call_pair_shared_pair x) {
    struct u32_slice_call_pair_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u32_slice_call_pair_shared_pair_equal(struct u32_slice_call_pair_shared_pair a, struct u32_slice_call_pair_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && slice_call_pair_equal(a.second, b.second)));
}
int u32_slice_call_pair_shared_pair_compare(struct u32_slice_call_pair_shared_pair a, struct u32_slice_call_pair_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : slice_call_pair_compare(a.second, b.second));
}
struct slice_call_pair slice_call_pair_clone(const struct slice_call_pair *x) {
    struct slice_call_pair copy = *x;
    copy.second = call_clone(&copy.second);
    return copy;
}
bool slice_call_pair_equal(const struct slice_call_pair *a, const struct slice_call_pair *b) {
    return slice_equal(a->first, b->first) && call_equal(&a->second, &b->second);
}
int slice_call_pair_compare(const struct slice_call_pair *a, const struct slice_call_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : call_compare(&a->second, &b->second);
}
struct syntax_span_u32_slice_call_pair_shared_pair_pair_set syntax_span_u32_slice_call_pair_shared_pair_pair_set_clone(struct syntax_span_u32_slice_call_pair_shared_pair_pair_set x) {
    struct syntax_span_u32_slice_call_pair_shared_pair_pair_set copy = COPY(x);
    EACH (item, copy) *item = syntax_span_u32_slice_call_pair_shared_pair_pair_clone(item);
    return copy;
}
bool syntax_span_u32_slice_call_pair_shared_pair_pair_set_equal(struct syntax_span_u32_slice_call_pair_shared_pair_pair_set a, struct syntax_span_u32_slice_call_pair_shared_pair_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_u32_slice_call_pair_shared_pair_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_u32_slice_call_pair_shared_pair_pair_set_compare(struct syntax_span_u32_slice_call_pair_shared_pair_pair_set a, struct syntax_span_u32_slice_call_pair_shared_pair_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_u32_slice_call_pair_shared_pair_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_u32_slice_call_pair_shared_pair_pair syntax_span_u32_slice_call_pair_shared_pair_pair_clone(const struct syntax_span_u32_slice_call_pair_shared_pair_pair *x) {
    struct syntax_span_u32_slice_call_pair_shared_pair_pair copy = *x;
    copy.second = u32_slice_call_pair_shared_pair_clone(copy.second);
    return copy;
}
bool syntax_span_u32_slice_call_pair_shared_pair_pair_equal(const struct syntax_span_u32_slice_call_pair_shared_pair_pair *a, const struct syntax_span_u32_slice_call_pair_shared_pair_pair *b) {
    return syntax_span_equal(a->first, b->first) && u32_slice_call_pair_shared_pair_equal(a->second, b->second);
}
int syntax_span_u32_slice_call_pair_shared_pair_pair_compare(const struct syntax_span_u32_slice_call_pair_shared_pair_pair *a, const struct syntax_span_u32_slice_call_pair_shared_pair_pair *b) {
    int order = syntax_span_compare(a->first, b->first);
    return order ? order : u32_slice_call_pair_shared_pair_compare(a->second, b->second);
}
struct alert_parts_part_option alert_parts_part_option_clone(struct alert_parts_part_option x) {
    return x;
}
bool alert_parts_part_option_equal(struct alert_parts_part_option a, struct alert_parts_part_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int alert_parts_part_option_compare(struct alert_parts_part_option a, struct alert_parts_part_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct ast_node_ref_call_pair ast_node_ref_call_pair_clone(const struct ast_node_ref_call_pair *x) {
    struct ast_node_ref_call_pair copy = *x;
    copy.second = call_clone(&copy.second);
    return copy;
}
bool ast_node_ref_call_pair_equal(const struct ast_node_ref_call_pair *a, const struct ast_node_ref_call_pair *b) {
    return (a->first == b->first || (a->first && b->first && ast_node_equal(a->first, b->first))) && call_equal(&a->second, &b->second);
}
int ast_node_ref_call_pair_compare(const struct ast_node_ref_call_pair *a, const struct ast_node_ref_call_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_node_compare(a->first, b->first));
    return order ? order : call_compare(&a->second, &b->second);
}
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_clone(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list x) {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_clone(item);
    return copy;
}
bool slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_equal(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list a, struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_compare(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list a, struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair_clone(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *x) {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair copy = *x;
    copy.first = slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_clone(copy.first);
    copy.second = u8_syntax_span_slice_triple_list_clone(copy.second);
    return copy;
}
bool slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair_equal(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *a, const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *b) {
    return slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_equal(a->first, b->first) && u8_syntax_span_slice_triple_list_equal(a->second, b->second);
}
int slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair_compare(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *a, const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_u8_syntax_span_slice_triple_list_pair *b) {
    int order = slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_list_compare(a->first, b->first);
    return order ? order : u8_syntax_span_slice_triple_list_compare(a->second, b->second);
}
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_clone(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *x) {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple copy = *x;
    copy.second = slice_lower_stale_answer_value_pair_list_clone(copy.second);
    return copy;
}
bool slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_equal(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *a, const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *b) {
    return slice_equal(a->first, b->first) && slice_lower_stale_answer_value_pair_list_equal(a->second, b->second) && (a->third == b->third || (a->third && b->third && task_equal(a->third, b->third)));
}
int slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_compare(const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *a, const struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_lower_stale_answer_value_pair_list_compare(a->second, b->second);
    return order ? order : (!a->third || !b->third ? !!a->third - !!b->third : task_compare(a->third, b->third));
}
struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option_clone(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option x) {
    struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option copy = x;
    if (copy.some) copy.value = slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_clone(&copy.value);
    return copy;
}
bool slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option_equal(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option a, struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option b) {
    return a.some == b.some && (!a.some || slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_equal(&a.value, &b.value));
}
int slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option_compare(struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option a, struct slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_slice_lower_stale_answer_value_pair_list_task_ref_triple_compare(&a.value, &b.value);
}
struct states_folded_option states_folded_option_clone(struct states_folded_option x) {
    struct states_folded_option copy = x;
    if (copy.some) copy.value = states_folded_clone(&copy.value);
    return copy;
}
bool states_folded_option_equal(struct states_folded_option a, struct states_folded_option b) {
    return a.some == b.some && (!a.some || states_folded_equal(&a.value, &b.value));
}
int states_folded_option_compare(struct states_folded_option a, struct states_folded_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return states_folded_compare(&a.value, &b.value);
}
struct transform_choice_bool_pair transform_choice_bool_pair_clone(const struct transform_choice_bool_pair *x) {
    struct transform_choice_bool_pair copy = *x;
    copy.first = transform_choice_clone(&copy.first);
    return copy;
}
bool transform_choice_bool_pair_equal(const struct transform_choice_bool_pair *a, const struct transform_choice_bool_pair *b) {
    return transform_choice_equal(&a->first, &b->first) && a->second == b->second;
}
int transform_choice_bool_pair_compare(const struct transform_choice_bool_pair *a, const struct transform_choice_bool_pair *b) {
    int order = transform_choice_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct transform_test_expr_ref_pair transform_test_expr_ref_pair_clone(struct transform_test_expr_ref_pair x) {
    return x;
}
bool transform_test_expr_ref_pair_equal(struct transform_test_expr_ref_pair a, struct transform_test_expr_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && expr_equal(a.second, b.second)));
}
int transform_test_expr_ref_pair_compare(struct transform_test_expr_ref_pair a, struct transform_test_expr_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expr_compare(a.second, b.second));
}
struct transform_test_expr_ref_pair_option transform_test_expr_ref_pair_option_clone(struct transform_test_expr_ref_pair_option x) {
    return x;
}
bool transform_test_expr_ref_pair_option_equal(struct transform_test_expr_ref_pair_option a, struct transform_test_expr_ref_pair_option b) {
    return a.some == b.some && (!a.some || transform_test_expr_ref_pair_equal(a.value, b.value));
}
int transform_test_expr_ref_pair_option_compare(struct transform_test_expr_ref_pair_option a, struct transform_test_expr_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_test_expr_ref_pair_compare(a.value, b.value);
}
struct design_theme_origin_pair design_theme_origin_pair_clone(const struct design_theme_origin_pair *x) {
    struct design_theme_origin_pair copy = *x;
    copy.first = design_clone(&copy.first);
    copy.second = theme_origin_clone(&copy.second);
    return copy;
}
bool design_theme_origin_pair_equal(const struct design_theme_origin_pair *a, const struct design_theme_origin_pair *b) {
    return design_equal(&a->first, &b->first) && theme_origin_equal(&a->second, &b->second);
}
int design_theme_origin_pair_compare(const struct design_theme_origin_pair *a, const struct design_theme_origin_pair *b) {
    int order = design_compare(&a->first, &b->first);
    return order ? order : theme_origin_compare(&a->second, &b->second);
}
struct design_theme_origin_pair_option design_theme_origin_pair_option_clone(struct design_theme_origin_pair_option x) {
    struct design_theme_origin_pair_option copy = x;
    if (copy.some) copy.value = design_theme_origin_pair_clone(&copy.value);
    return copy;
}
bool design_theme_origin_pair_option_equal(struct design_theme_origin_pair_option a, struct design_theme_origin_pair_option b) {
    return a.some == b.some && (!a.some || design_theme_origin_pair_equal(&a.value, &b.value));
}
int design_theme_origin_pair_option_compare(struct design_theme_origin_pair_option a, struct design_theme_origin_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return design_theme_origin_pair_compare(&a.value, &b.value);
}
struct render_scope_option render_scope_option_clone(struct render_scope_option x) {
    struct render_scope_option copy = x;
    if (copy.some) copy.value = render_scope_clone(&copy.value);
    return copy;
}
bool render_scope_option_equal(struct render_scope_option a, struct render_scope_option b) {
    return a.some == b.some && (!a.some || render_scope_equal(&a.value, &b.value));
}
int render_scope_option_compare(struct render_scope_option a, struct render_scope_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return render_scope_compare(&a.value, &b.value);
}
struct termination_site_size_size_triple termination_site_size_size_triple_clone(struct termination_site_size_size_triple x) {
    return x;
}
bool termination_site_size_size_triple_equal(struct termination_site_size_size_triple a, struct termination_site_size_size_triple b) {
    return termination_site_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int termination_site_size_size_triple_compare(struct termination_site_size_size_triple a, struct termination_site_size_size_triple b) {
    int order = termination_site_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct site_bound_list_visits_pair site_bound_list_visits_pair_clone(const struct site_bound_list_visits_pair *x) {
    struct site_bound_list_visits_pair copy = *x;
    copy.first = site_bound_list_clone(copy.first);
    return copy;
}
bool site_bound_list_visits_pair_equal(const struct site_bound_list_visits_pair *a, const struct site_bound_list_visits_pair *b) {
    return site_bound_list_equal(a->first, b->first) && visits_equal(&a->second, &b->second);
}
int site_bound_list_visits_pair_compare(const struct site_bound_list_visits_pair *a, const struct site_bound_list_visits_pair *b) {
    int order = site_bound_list_compare(a->first, b->first);
    return order ? order : visits_compare(&a->second, &b->second);
}
struct coverage_option coverage_option_clone(struct coverage_option x) {
    return x;
}
bool coverage_option_equal(struct coverage_option a, struct coverage_option b) {
    return a.some == b.some && (!a.some || coverage_equal(&a.value, &b.value));
}
int coverage_option_compare(struct coverage_option a, struct coverage_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return coverage_compare(&a.value, &b.value);
}
struct site_bound_list_visits_size_coverage_option_tuple site_bound_list_visits_size_coverage_option_tuple_clone(const struct site_bound_list_visits_size_coverage_option_tuple *x) {
    struct site_bound_list_visits_size_coverage_option_tuple copy = *x;
    copy.first = site_bound_list_clone(copy.first);
    return copy;
}
bool site_bound_list_visits_size_coverage_option_tuple_equal(const struct site_bound_list_visits_size_coverage_option_tuple *a, const struct site_bound_list_visits_size_coverage_option_tuple *b) {
    return site_bound_list_equal(a->first, b->first) && visits_equal(&a->second, &b->second) && a->third == b->third && coverage_option_equal(a->fourth, b->fourth);
}
int site_bound_list_visits_size_coverage_option_tuple_compare(const struct site_bound_list_visits_size_coverage_option_tuple *a, const struct site_bound_list_visits_size_coverage_option_tuple *b) {
    int order = site_bound_list_compare(a->first, b->first);
    if (!order) order = visits_compare(&a->second, &b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : coverage_option_compare(a->fourth, b->fourth);
}
struct code_instruction_option code_instruction_option_clone(struct code_instruction_option x) {
    return x;
}
bool code_instruction_option_equal(struct code_instruction_option a, struct code_instruction_option b) {
    return a.some == b.some && (!a.some || code_instruction_equal(&a.value, &b.value));
}
int code_instruction_option_compare(struct code_instruction_option a, struct code_instruction_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return code_instruction_compare(&a.value, &b.value);
}
struct ast_attr_ref_invocation_pair ast_attr_ref_invocation_pair_clone(struct ast_attr_ref_invocation_pair x) {
    return x;
}
bool ast_attr_ref_invocation_pair_equal(struct ast_attr_ref_invocation_pair a, struct ast_attr_ref_invocation_pair b) {
    return (a.first == b.first || (a.first && b.first && ast_attr_equal(a.first, b.first))) && invocation_equal(a.second, b.second);
}
int ast_attr_ref_invocation_pair_compare(struct ast_attr_ref_invocation_pair a, struct ast_attr_ref_invocation_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_attr_compare(a.first, b.first));
    return order ? order : invocation_compare(a.second, b.second);
}
struct ast_attr_ref_invocation_pair_option ast_attr_ref_invocation_pair_option_clone(struct ast_attr_ref_invocation_pair_option x) {
    return x;
}
bool ast_attr_ref_invocation_pair_option_equal(struct ast_attr_ref_invocation_pair_option a, struct ast_attr_ref_invocation_pair_option b) {
    return a.some == b.some && (!a.some || ast_attr_ref_invocation_pair_equal(a.value, b.value));
}
int ast_attr_ref_invocation_pair_option_compare(struct ast_attr_ref_invocation_pair_option a, struct ast_attr_ref_invocation_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_attr_ref_invocation_pair_compare(a.value, b.value);
}
struct ast_component_ref_call_ast_node_list_triple ast_component_ref_call_ast_node_list_triple_clone(const struct ast_component_ref_call_ast_node_list_triple *x) {
    struct ast_component_ref_call_ast_node_list_triple copy = *x;
    copy.second = call_clone(&copy.second);
    copy.third = ast_node_list_clone(copy.third);
    return copy;
}
bool ast_component_ref_call_ast_node_list_triple_equal(const struct ast_component_ref_call_ast_node_list_triple *a, const struct ast_component_ref_call_ast_node_list_triple *b) {
    return (a->first == b->first || (a->first && b->first && ast_component_equal(a->first, b->first))) && call_equal(&a->second, &b->second) && ast_node_list_equal(a->third, b->third);
}
int ast_component_ref_call_ast_node_list_triple_compare(const struct ast_component_ref_call_ast_node_list_triple *a, const struct ast_component_ref_call_ast_node_list_triple *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : ast_component_compare(a->first, b->first));
    if (!order) order = call_compare(&a->second, &b->second);
    return order ? order : ast_node_list_compare(a->third, b->third);
}
struct ast_component_ref_call_ast_node_list_triple_option ast_component_ref_call_ast_node_list_triple_option_clone(struct ast_component_ref_call_ast_node_list_triple_option x) {
    struct ast_component_ref_call_ast_node_list_triple_option copy = x;
    if (copy.some) copy.value = ast_component_ref_call_ast_node_list_triple_clone(&copy.value);
    return copy;
}
bool ast_component_ref_call_ast_node_list_triple_option_equal(struct ast_component_ref_call_ast_node_list_triple_option a, struct ast_component_ref_call_ast_node_list_triple_option b) {
    return a.some == b.some && (!a.some || ast_component_ref_call_ast_node_list_triple_equal(&a.value, &b.value));
}
int ast_component_ref_call_ast_node_list_triple_option_compare(struct ast_component_ref_call_ast_node_list_triple_option a, struct ast_component_ref_call_ast_node_list_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_component_ref_call_ast_node_list_triple_compare(&a.value, &b.value);
}
struct unit_lower_error_result unit_lower_error_result_clone(const struct unit_lower_error_result *x) {
    return *x;
}
bool unit_lower_error_result_equal(const struct unit_lower_error_result *a, const struct unit_lower_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : lower_error_equal(&a->error, &b->error);
}
int unit_lower_error_result_compare(const struct unit_lower_error_result *a, const struct unit_lower_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : lower_error_compare(&a->error, &b->error);
}
struct unit_lower_error_result_option unit_lower_error_result_option_clone(struct unit_lower_error_result_option x) {
    return x;
}
bool unit_lower_error_result_option_equal(struct unit_lower_error_result_option a, struct unit_lower_error_result_option b) {
    return a.some == b.some && (!a.some || unit_lower_error_result_equal(&a.value, &b.value));
}
int unit_lower_error_result_option_compare(struct unit_lower_error_result_option a, struct unit_lower_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return unit_lower_error_result_compare(&a.value, &b.value);
}
struct element_step_inside_pair element_step_inside_pair_clone(const struct element_step_inside_pair *x) {
    struct element_step_inside_pair copy = *x;
    copy.first = element_step_clone(&copy.first);
    copy.second = inside_clone(&copy.second);
    return copy;
}
bool element_step_inside_pair_equal(const struct element_step_inside_pair *a, const struct element_step_inside_pair *b) {
    return element_step_equal(&a->first, &b->first) && inside_equal(&a->second, &b->second);
}
int element_step_inside_pair_compare(const struct element_step_inside_pair *a, const struct element_step_inside_pair *b) {
    int order = element_step_compare(&a->first, &b->first);
    return order ? order : inside_compare(&a->second, &b->second);
}
struct slice_fetch_map slice_fetch_map_clone(struct slice_fetch_map x) {
    struct slice_fetch_map copy = COPY(x);
    EACH (item, copy) {
        item->value = fetch_clone(&item->value);
    }
    return copy;
}
bool slice_fetch_map_equal(struct slice_fetch_map a, struct slice_fetch_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && fetch_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_fetch_map_compare(struct slice_fetch_map a, struct slice_fetch_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fetch_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct warnings_paints_option warnings_paints_option_clone(struct warnings_paints_option x) {
    return x;
}
bool warnings_paints_option_equal(struct warnings_paints_option a, struct warnings_paints_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int warnings_paints_option_compare(struct warnings_paints_option a, struct warnings_paints_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct origin_state_option origin_state_option_clone(struct origin_state_option x) {
    struct origin_state_option copy = x;
    if (copy.some) copy.value = origin_state_clone(&copy.value);
    return copy;
}
bool origin_state_option_equal(struct origin_state_option a, struct origin_state_option b) {
    return a.some == b.some && (!a.some || origin_state_equal(&a.value, &b.value));
}
int origin_state_option_compare(struct origin_state_option a, struct origin_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return origin_state_compare(&a.value, &b.value);
}
struct code_state_option code_state_option_clone(struct code_state_option x) {
    struct code_state_option copy = x;
    if (copy.some) copy.value = code_state_clone(&copy.value);
    return copy;
}
bool code_state_option_equal(struct code_state_option a, struct code_state_option b) {
    return a.some == b.some && (!a.some || code_state_equal(&a.value, &b.value));
}
int code_state_option_compare(struct code_state_option a, struct code_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return code_state_compare(&a.value, &b.value);
}
struct size_code_state_pair_list size_code_state_pair_list_clone(struct size_code_state_pair_list x) {
    struct size_code_state_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_code_state_pair_clone(item);
    return copy;
}
bool size_code_state_pair_list_equal(struct size_code_state_pair_list a, struct size_code_state_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_code_state_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_code_state_pair_list_compare(struct size_code_state_pair_list a, struct size_code_state_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_code_state_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_code_state_pair size_code_state_pair_clone(const struct size_code_state_pair *x) {
    struct size_code_state_pair copy = *x;
    copy.second = code_state_clone(&copy.second);
    return copy;
}
bool size_code_state_pair_equal(const struct size_code_state_pair *a, const struct size_code_state_pair *b) {
    return a->first == b->first && code_state_equal(&a->second, &b->second);
}
int size_code_state_pair_compare(const struct size_code_state_pair *a, const struct size_code_state_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : code_state_compare(&a->second, &b->second);
}
struct evaluation_option evaluation_option_clone(struct evaluation_option x) {
    return x;
}
bool evaluation_option_equal(struct evaluation_option a, struct evaluation_option b) {
    return a.some == b.some && (!a.some || evaluation_equal(&a.value, &b.value));
}
int evaluation_option_compare(struct evaluation_option a, struct evaluation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return evaluation_compare(&a.value, &b.value);
}
struct evaluation_bool_pair evaluation_bool_pair_clone(const struct evaluation_bool_pair *x) {
    return *x;
}
bool evaluation_bool_pair_equal(const struct evaluation_bool_pair *a, const struct evaluation_bool_pair *b) {
    return evaluation_equal(&a->first, &b->first) && a->second == b->second;
}
int evaluation_bool_pair_compare(const struct evaluation_bool_pair *a, const struct evaluation_bool_pair *b) {
    int order = evaluation_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct origin_origin_option origin_origin_option_clone(struct origin_origin_option x) {
    struct origin_origin_option copy = x;
    if (copy.some) copy.value = origin_origin_clone(&copy.value);
    return copy;
}
bool origin_origin_option_equal(struct origin_origin_option a, struct origin_origin_option b) {
    return a.some == b.some && (!a.some || origin_origin_equal(&a.value, &b.value));
}
int origin_origin_option_compare(struct origin_origin_option a, struct origin_origin_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return origin_origin_compare(&a.value, &b.value);
}
struct ast_node_ref_keyframes_limit_option_pair_list_option ast_node_ref_keyframes_limit_option_pair_list_option_clone(struct ast_node_ref_keyframes_limit_option_pair_list_option x) {
    struct ast_node_ref_keyframes_limit_option_pair_list_option copy = x;
    if (copy.some) copy.value = ast_node_ref_keyframes_limit_option_pair_list_clone(copy.value);
    return copy;
}
bool ast_node_ref_keyframes_limit_option_pair_list_option_equal(struct ast_node_ref_keyframes_limit_option_pair_list_option a, struct ast_node_ref_keyframes_limit_option_pair_list_option b) {
    return a.some == b.some && (!a.some || ast_node_ref_keyframes_limit_option_pair_list_equal(a.value, b.value));
}
int ast_node_ref_keyframes_limit_option_pair_list_option_compare(struct ast_node_ref_keyframes_limit_option_pair_list_option a, struct ast_node_ref_keyframes_limit_option_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ast_node_ref_keyframes_limit_option_pair_list_compare(a.value, b.value);
}
struct attribute_arms_u8_list_pair attribute_arms_u8_list_pair_clone(const struct attribute_arms_u8_list_pair *x) {
    struct attribute_arms_u8_list_pair copy = *x;
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool attribute_arms_u8_list_pair_equal(const struct attribute_arms_u8_list_pair *a, const struct attribute_arms_u8_list_pair *b) {
    return attribute_arms_equal(&a->first, &b->first) && u8_list_equal(a->second, b->second);
}
int attribute_arms_u8_list_pair_compare(const struct attribute_arms_u8_list_pair *a, const struct attribute_arms_u8_list_pair *b) {
    int order = attribute_arms_compare(&a->first, &b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct attribute_arms_u8_list_pair_option attribute_arms_u8_list_pair_option_clone(struct attribute_arms_u8_list_pair_option x) {
    struct attribute_arms_u8_list_pair_option copy = x;
    if (copy.some) copy.value = attribute_arms_u8_list_pair_clone(&copy.value);
    return copy;
}
bool attribute_arms_u8_list_pair_option_equal(struct attribute_arms_u8_list_pair_option a, struct attribute_arms_u8_list_pair_option b) {
    return a.some == b.some && (!a.some || attribute_arms_u8_list_pair_equal(&a.value, &b.value));
}
int attribute_arms_u8_list_pair_option_compare(struct attribute_arms_u8_list_pair_option a, struct attribute_arms_u8_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return attribute_arms_u8_list_pair_compare(&a.value, &b.value);
}
struct lower_values_value_list_option lower_values_value_list_option_clone(struct lower_values_value_list_option x) {
    struct lower_values_value_list_option copy = x;
    if (copy.some) copy.value = lower_values_value_list_clone(copy.value);
    return copy;
}
bool lower_values_value_list_option_equal(struct lower_values_value_list_option a, struct lower_values_value_list_option b) {
    return a.some == b.some && (!a.some || lower_values_value_list_equal(a.value, b.value));
}
int lower_values_value_list_option_compare(struct lower_values_value_list_option a, struct lower_values_value_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lower_values_value_list_compare(a.value, b.value);
}
struct plurals_selector_u16_bool_pair_list_pair plurals_selector_u16_bool_pair_list_pair_clone(const struct plurals_selector_u16_bool_pair_list_pair *x) {
    struct plurals_selector_u16_bool_pair_list_pair copy = *x;
    copy.second = u16_bool_pair_list_clone(copy.second);
    return copy;
}
bool plurals_selector_u16_bool_pair_list_pair_equal(const struct plurals_selector_u16_bool_pair_list_pair *a, const struct plurals_selector_u16_bool_pair_list_pair *b) {
    return plurals_selector_equal(&a->first, &b->first) && u16_bool_pair_list_equal(a->second, b->second);
}
int plurals_selector_u16_bool_pair_list_pair_compare(const struct plurals_selector_u16_bool_pair_list_pair *a, const struct plurals_selector_u16_bool_pair_list_pair *b) {
    int order = plurals_selector_compare(&a->first, &b->first);
    return order ? order : u16_bool_pair_list_compare(a->second, b->second);
}
struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple capture_sites_bool_profile_bool_component_tier_slice_option_tuple_clone(const struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple *x) {
    return *x;
}
bool capture_sites_bool_profile_bool_component_tier_slice_option_tuple_equal(const struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple *a, const struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple *b) {
    return capture_sites_equal(a->first, b->first) && a->second == b->second && a->third == b->third && a->fourth == b->fourth && a->fifth == b->fifth && slice_option_equal(a->sixth, b->sixth);
}
int capture_sites_bool_profile_bool_component_tier_slice_option_tuple_compare(const struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple *a, const struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple *b) {
    int order = capture_sites_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    if (!order) order = (a->fifth > b->fifth) - (a->fifth < b->fifth);
    return order ? order : slice_option_compare(a->sixth, b->sixth);
}
struct capture_sites_profile_bool_component_tier_tuple capture_sites_profile_bool_component_tier_tuple_clone(struct capture_sites_profile_bool_component_tier_tuple x) {
    return x;
}
bool capture_sites_profile_bool_component_tier_tuple_equal(struct capture_sites_profile_bool_component_tier_tuple a, struct capture_sites_profile_bool_component_tier_tuple b) {
    return capture_sites_equal(a.first, b.first) && a.second == b.second && a.third == b.third && a.fourth == b.fourth;
}
int capture_sites_profile_bool_component_tier_tuple_compare(struct capture_sites_profile_bool_component_tier_tuple a, struct capture_sites_profile_bool_component_tier_tuple b) {
    int order = capture_sites_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    if (!order) order = (a.third > b.third) - (a.third < b.third);
    return order ? order : (a.fourth > b.fourth) - (a.fourth < b.fourth);
}
struct warnings_stop_ref_slice_pair warnings_stop_ref_slice_pair_clone(struct warnings_stop_ref_slice_pair x) {
    return x;
}
bool warnings_stop_ref_slice_pair_equal(struct warnings_stop_ref_slice_pair a, struct warnings_stop_ref_slice_pair b) {
    return (a.first == b.first || (a.first && b.first && warnings_stop_equal(a.first, b.first))) && slice_equal(a.second, b.second);
}
int warnings_stop_ref_slice_pair_compare(struct warnings_stop_ref_slice_pair a, struct warnings_stop_ref_slice_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : warnings_stop_compare(a.first, b.first));
    return order ? order : slice_compare(a.second, b.second);
}
struct warnings_stop_ref_slice_pair_option warnings_stop_ref_slice_pair_option_clone(struct warnings_stop_ref_slice_pair_option x) {
    return x;
}
bool warnings_stop_ref_slice_pair_option_equal(struct warnings_stop_ref_slice_pair_option a, struct warnings_stop_ref_slice_pair_option b) {
    return a.some == b.some && (!a.some || warnings_stop_ref_slice_pair_equal(a.value, b.value));
}
int warnings_stop_ref_slice_pair_option_compare(struct warnings_stop_ref_slice_pair_option a, struct warnings_stop_ref_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return warnings_stop_ref_slice_pair_compare(a.value, b.value);
}
struct u64_remedy_pair_list u64_remedy_pair_list_clone(struct u64_remedy_pair_list x) {
    struct u64_remedy_pair_list copy = COPY(x);
    return copy;
}
bool u64_remedy_pair_list_equal(struct u64_remedy_pair_list a, struct u64_remedy_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_remedy_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_remedy_pair_list_compare(struct u64_remedy_pair_list a, struct u64_remedy_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_remedy_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int slice_context_key_pair_order(const void *a, const void *b) {
    return slice_context_key_pair_compare((*(const struct slice_context_key_pair *)a), (*(const struct slice_context_key_pair *)b));
}
int slice_parents_pair_order(const void *a, const void *b) {
    return slice_parents_pair_compare((*(const struct slice_parents_pair *)a), (*(const struct slice_parents_pair *)b));
}
int termination_input_order(const void *a, const void *b) {
    return termination_input_compare((*(const struct termination_input *)a), (*(const struct termination_input *)b));
}
int bindings_name_order(const void *a, const void *b) {
    return bindings_name_compare(&(*(const struct bindings_name *)a), &(*(const struct bindings_name *)b));
}
int coverage_kind_u64_pair_order(const void *a, const void *b) {
    return coverage_kind_u64_pair_compare((*(const struct coverage_kind_u64_pair *)a), (*(const struct coverage_kind_u64_pair *)b));
}
int u32_slice_call_pair_shared_pair_order(const void *a, const void *b) {
    return u32_slice_call_pair_shared_pair_compare((*(const struct u32_slice_call_pair_shared_pair *)a), (*(const struct u32_slice_call_pair_shared_pair *)b));
}
int slice_call_pair_shared_order(const void *a, const void *b) {
    return (!(*(struct slice_call_pair * const *)a) || !(*(struct slice_call_pair * const *)b) ? !!(*(struct slice_call_pair * const *)a) - !!(*(struct slice_call_pair * const *)b) : slice_call_pair_compare(&(*(*(struct slice_call_pair * const *)a)), &(*(*(struct slice_call_pair * const *)b))));
}
int syntax_span_u32_slice_call_pair_shared_pair_pair_order(const void *a, const void *b) {
    return syntax_span_u32_slice_call_pair_shared_pair_pair_compare(&(*(const struct syntax_span_u32_slice_call_pair_shared_pair_pair *)a), &(*(const struct syntax_span_u32_slice_call_pair_shared_pair_pair *)b));
}
int slice_call_pair_order(const void *a, const void *b) {
    return slice_call_pair_compare(&(*(const struct slice_call_pair *)a), &(*(const struct slice_call_pair *)b));
}
int ast_node_ref_call_pair_order(const void *a, const void *b) {
    return ast_node_ref_call_pair_compare(&(*(const struct ast_node_ref_call_pair *)a), &(*(const struct ast_node_ref_call_pair *)b));
}
int scope_key_order(const void *a, const void *b) {
    return scope_key_compare((*(const struct scope_key *)a), (*(const struct scope_key *)b));
}
