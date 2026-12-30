// contract/lower/src/collection.rs
#include "lower.h"

static bool lower_lowerer_check_reorder_key(struct lower_lowerer *self, const struct expr *key,
                                            const struct types_scope *scope, struct lower_error *error);
static bool lower_lowerer_check_group(struct lower_lowerer *self, bool virtualized,
                                      struct ast_attr_list attrs, struct ast_node_list children,
                                      const struct types_scope *scope, struct lower_error *error);
static bool lower_lowerer_check_row_keys(struct lower_lowerer *self, const struct ast_attr *keep,
                                         struct ast_node_list children, const struct types_scope *scope,
                                         struct lower_error *error);

// The item type of a list or of a bounded list; null for any other type.
static const struct types_ty *list_item(const struct types_ty *t) {
    if (t->kind == TYPES_TY_LIST)
        return t->list;
    if (t->kind == TYPES_TY_BOUNDED_LIST)
        return t->bounded_list.item;
    return nullptr;
}

// The `for` that is the only child of a list; null otherwise.
static const struct ast_node *sole_each(struct ast_node_list children) {
    if (children.count == 1 && children.at[0].kind == AST_NODE_EACH)
        return &children.at[0];
    return nullptr;
}

// The type of the items that a `for` loops over; unknown when its list is no list.
static struct types_ty each_item(const struct expr *list, const struct types_scope *scope,
                                 const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error ignored;
    if (inference_infer(list, scope, shapes, &ty, &ignored)) {
        const struct types_ty *item = list_item(&ty);
        if (item)
            return *item;
    }
    return (struct types_ty){TYPES_TY_UNKNOWN};
}

// The first attribute with this name; null when there is none.
static const struct ast_attr *attr_of_name(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// Whether a `height` or a `max-height` limits the box of a list.
static bool height_bounded(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_is(a->name, "height") && scroll_bounds_limits_height(&a->value))
            return true;
        if (slice_is(a->name, "max-height")
            && (scroll_bounds_limits_height(&a->value) || scroll_bounds_is_keyword(&a->value, TEXT("none"))))
            return true;
    }
    return false;
}

// The attributes of a node, with the rows of its class after them.
static struct ast_attr_list with_class_rows(struct lower_lowerer *self, struct ast_attr_list attrs) {
    struct ast_attr_list out = ast_attr_list_clone(attrs);
    struct slice_ast_attr_list_pair_option rows = {};
    struct lower_error ignored;
    if (lower_lowerer_class_rows(self, attrs, &rows, &ignored) && rows.some)
        EXTEND(&out, rows.value.second);
    return out;
}

// The kind of a row key as the messages name it; none for a type that no row key has.
static struct slice_option row_kind(const struct types_ty *t) {
    switch (t->kind) {
    case TYPES_TY_STRING:
    case TYPES_TY_ENUM:
        return (struct slice_option){true, TEXT("string")};
    case TYPES_TY_NUMBER:
        return (struct slice_option){true, TEXT("number")};
    case TYPES_TY_BOOL:
        return (struct slice_option){true, TEXT("bool")};
    case TYPES_TY_ID:
        if (t->id.carrier == ID_CARRIER_STRING)
            return (struct slice_option){true, TEXT("string")};
        return (struct slice_option){true, TEXT("number")};
    default:
        return (struct slice_option){};
    }
}

// `length(keys) > 0`.
static struct expr holds_some(struct expr keys, struct syntax_span at) {
    struct expr_list args = {};
    PUSH(&args, keys);
    struct expr length = {EXPR_CALL, .call = {TEXT("length"), args, at}};
    struct expr zero = {EXPR_NUMBER, .number = {0, at}};
    return (struct expr){EXPR_BINARY, .binary = {BIN_OP_GT, BOX(length), BOX(zero), at}};
}

// collection.rs:726-779
bool lower_lowerer_bind_selection(struct lower_lowerer *self, const struct ast_attr *a, uint32_t *out,
                                  struct lower_error *error) {
    if (a->value.kind != EXPR_IDENT)
        return error_err(TEXT("lower-attr-type"), TEXT("List `bind` requires a state name."), a->span, error);
    struct slice name = a->value.ident.name;
    struct syntax_span span = a->value.ident.span;
    const struct size_size_result *named = slice_size_size_result_map_get(self->slot_names, name);
    if (!named || !named->ok)
        return error_err(TEXT("lower-attr-type"), TEXT("Bind this list to a state of its own component."),
                         span, error);
    size_t i = named->value;
    uint32_t slot = self->slots.at[i];
    uint32_t ty = plan_slot(&self->b.plan, slot)->ty;
    struct slice anchor = format("@anchor_{}", name);
    EACH (pair, self->list_anchors)
        if (pair->first == i)
            return error_err(TEXT("lower-attr-type"), TEXT("Give each list its own state for `bind`."), span,
                             error);
    uint32_t string;
    struct types_ty text = {TYPES_TY_STRING};
    TRY(lower_lowerer_ty_id(self, &text, &string, error));
    struct plan_value empty_value = {PLAN_VALUE_STR, .str = TEXT("")};
    struct plan_code empty = plan_builder_constant(&self->b, &empty_value);
    uint32_t origin = plan_builder_slot(&self->b, anchor, string, empty);
    PUSH(&self->list_anchors, {i, origin});
    struct asm_ body = asm__new();
    asm__store_slot(asm__load_param(&body, 0), slot);
    asm__store_slot(asm__load_param(&body, 1), origin);
    struct plan_code code = plan_builder_code(&self->b, body);
    struct slice setter = format("@__bind_list_{}", name);
    if (self->sites) {
        if (!self->sites->list_selection.some)
            self->sites->list_selection = (struct syntax_span_option){true, a->span};
        struct sites_declared slot_site = {.name = anchor, .span = a->span};
        PUSH(&self->sites->slots, slot_site);
        struct sites_declared action_site = {.name = setter, .span = a->span};
        PUSH(&self->sites->actions, action_site);
    }
    struct slice_u32_pair_list params = {};
    PUSH(&params, {TEXT("keys"), ty});
    PUSH(&params, {TEXT("anchor"), string});
    struct u32_list writes = {};
    PUSH(&writes, slot);
    PUSH(&writes, origin);
    *out = plan_builder_action(&self->b, setter, params, writes, code);
    return true;
}

// collection.rs:782-820
bool lower_lowerer_holds_selection(struct lower_lowerer *self, const struct ast_attr *delete,
                                   struct ast_attr_list attrs, const struct types_scope *scope,
                                   struct expr *out, struct lower_error *error) {
    const struct ast_attr *bind = collection_literal(attrs, TEXT("bind"));
    if (!bind)
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("On a `list`, `delete` runs for the rows that a person selected, and this list has no "
                 "`bind` for them. Add `bind=` with a state for their keys, or write `delete=` on the "
                 "row that a swipe deletes."),
            delete->span, error);
    struct syntax_span at = delete->span;
    struct expr *state = BOX(expr_clone(&bind->value));
    struct types_ty probed = {};
    struct slice_syntax_span_pair probe_error = {};
    bool probed_ok = types_scope_probe(scope, &bind->value, &self->types->shapes, &probed, &probe_error);
    if (probed_ok && probed.kind == TYPES_TY_OPTION
        && (probed.option->kind == TYPES_TY_LIST || probed.option->kind == TYPES_TY_BOUNDED_LIST)) {
        struct slice keys = TEXT("selectedKeys");
        struct expr keys_ident = {EXPR_IDENT, .ident = {keys, at}};
        struct expr *some = BOX(holds_some(keys_ident, at));
        struct expr false_value = {EXPR_BOOL, .bool_ = {false, at}};
        *out = (struct expr){EXPR_MATCH, .match = {state, keys, some, BOX(false_value), at}};
        return true;
    }
    if (probed_ok && probed.kind == TYPES_TY_OPTION) {
        struct expr none_value = {EXPR_NONE, .none = at};
        *out = (struct expr){EXPR_BINARY, .binary = {BIN_OP_NE, state, BOX(none_value), at}};
        return true;
    }
    *out = holds_some(expr_clone(&bind->value), at);
    return true;
}

// collection.rs:822-964
bool lower_lowerer_check_collection(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs,
                                    struct ast_node_list children, struct syntax_span span,
                                    const struct types_scope *scope, bool grouped,
                                    struct lower_error *error) {
    bool virtualized = collection_is_virtual_list(tag, attrs);
    if (!virtualized)
        EACH (a, attrs)
            if (slice_in(a->name, "reachstart", "reachend"))
                return error_err(TEXT("lower-collection-edge"), vocab_collection_edge_refusal(a->name),
                                 a->span, error);
    const struct ast_attr *margin = collection_literal(attrs, TEXT("reach-margin"));
    if (margin)
        TRY(collection_reach_margin(margin, virtualized, error));
    const struct ast_attr *keep = collection_literal(attrs, TEXT("keep-mounted"));
    if (keep) {
        if (!virtualized)
            return error_err(
                TEXT("lower-list-virtualized"),
                TEXT("`keep-mounted` names rows a virtualized list keeps mounted wherever its window is; "
                     "it goes on `list virtualized=true`, whose rows are the only ones that unmount"),
                keep->span, error);
        TRY(lower_lowerer_check_row_keys(self, keep, children, scope, error));
    }
    const struct ast_attr *bind = collection_literal(attrs, TEXT("bind"));
    if (bind) {
        if (!virtualized)
            return error_err(TEXT("lower-list-virtualized"),
                             TEXT("List `bind` requires `virtualized=true` and one keyed loop."), bind->span,
                             error);
        TRY(lower_lowerer_check_row_keys(self, bind, children, scope, error));
    }
    const struct ast_attr *reorder = collection_literal(attrs, TEXT("reorderdrop"));
    if (reorder && !virtualized && !grouped) {
        if (!slice_is(tag, "list") || !collection_tile_grid(self, attrs, children))
            return error_err(
                TEXT("lower-reorder-collection"),
                TEXT("Use `reorderdrop` on a vertical `list virtualized=true` or, on Android and web, a "
                     "`list` with a wrapping flex row or grid columns. "
                     "Give the list an `id` and one direct `for` keyed by a string. "
                     "Wrap each tile in one visible in-flow element with a fixed numeric width and "
                     "height. Keep its sizing and padding fixed. "
                     "Put borders with varying widths or styles on a child. "
                     "Set each handle's `reorderFor` to the list's `id`."),
                reorder->span, error);
        if (self->sites)
            syntax_span_set_add(&self->sites->grid_reorder, reorder->span);
    }
    TRY(lower_lowerer_check_group(self, virtualized, attrs, children, scope, error));
    if (reorder) {
        const struct ast_node *each = sole_each(children);
        if (each) {
            struct types_ty item = each_item(&each->each.list, scope, &self->types->shapes);
            struct types_scope inner = types_scope_clone(scope);
            types_scope_push_each(&inner, each->each.var, each->each.index, item);
            TRY(lower_lowerer_check_reorder_key(self, &each->each.key, &inner, error));
        }
    }
    const struct ast_attr *opt = attr_of_name(attrs, TEXT("virtualized"));
    if (!opt)
        return true;
    if (!slice_is(tag, "list") || opt->value.kind != EXPR_BOOL)
        return error_err(TEXT("lower-collection-opt-in"),
                         TEXT("`virtualized` requires a literal boolean on `list`"), opt->span, error);
    if (!opt->value.bool_.value)
        return true;
    const struct ast_attr *id = collection_literal(attrs, TEXT("id"));
    if (id)
        TRY(lower_lowerer_check_visible_keys(self, &id->value, children, scope, error));
    bool row = collection_row_list(attrs);
    TRY(lower_lowerer_collection_axis(self, attrs, row, span, scope, error));
    // Computed bounds are checked by the bake's measured-layout lint.
    // Merely spelling `auto` or a non-growing flex is not a bound. `max-height="none"`
    // asks for a list that scrolls with the page, which the web windows.
    if (!row && !scroll_bounds_flex_bounds(attrs) && !height_bounded(attrs))
        return error_err(
            TEXT("lower-collection-unbounded"),
            TEXT("a virtualized list needs height, max-height, or flex constraining its vertical scrollport"),
            span, error);
    // A class's rows are its literals: a percentage there is refused too.
    struct ast_attr_list own = with_class_rows(self, attrs);
    lower_lowerer_fold_margin_templates(self, &own);
    TRY(lower_lowerer_collection_inset(self, own, row, scope, error));
    TRY(lower_lowerer_collection_flow(self, own, attrs.count, (struct bool_option){true, row},
                                      (struct slice_option_x2){}, error));
    const struct ast_node *each = sole_each(children);
    if (!each)
        return error_err(
            TEXT("lower-collection-template"),
            TEXT("a virtualized list holds exactly one direct `for` and nothing beside it; a header, "
                 "footer, loading or streaming row is a row of that `for`'s collection, appended by a "
                 "derive (docs/recipes/long-lists.md)"),
            span, error);
    TRY(lower_lowerer_check_nested(self, each->each.body, false, error));
    struct ast_node_list body_nodes = each->each.body;
    if (body_nodes.count != 1 || body_nodes.at[0].kind != AST_NODE_ELEMENT)
        return error_err(
            TEXT("lower-collection-template"),
            TEXT("a `for` in a virtualized list needs exactly one element flow root (wrap conditional "
                 "or multiple roots in column)"),
            span, error);
    const struct ast_node *element = &body_nodes.at[0];
    if (slice_is(element->element.tag, "dialog"))
        return error_err(TEXT("lower-collection-flow"),
                         TEXT("a virtual row root must participate in normal flow"), span, error);
    // An unknown class is the node's own refusal; here it has no rows.
    struct ast_attr_list expanded = with_class_rows(self, element->element.attrs);
    lower_lowerer_fold_margin_templates(self, &expanded);
    struct slice_option_x2 names = {};
    names.at[0] = (struct slice_option){true, each->each.var};
    names.at[1] = each->each.index;
    return lower_lowerer_collection_flow(self, expanded, element->element.attrs.count, (struct bool_option){},
                                         names, error);
}

// collection.rs:968-977
// `reorderdrop`'s action takes the dragged row's key and the key it lands before as strings, and
// a host lifts no row keyed otherwise.
static bool lower_lowerer_check_reorder_key(struct lower_lowerer *self, const struct expr *key,
                                            const struct types_scope *scope, struct lower_error *error) {
    struct types_ty ty = {};
    struct slice_syntax_span_pair probe_error = {};
    if (types_scope_probe(scope, key, &self->types->shapes, &ty, &probe_error) && !types_ty_is_string(&ty)
        && types_ty_is_complete(&ty))
        return error_err(
            TEXT("lower-reorder-key"),
            format("`reorderdrop` passes row keys as strings, so key this `for` by a string that "
                   "identifies the item, not by a `{}`",
                   types_ty_text(&ty)),
            expr_span(key), error);
    return true;
}

// collection.rs:984-1019
// `reorderGroup` (@ref LLP 1094 D1): lists that share one exchange rows, so each takes the drop
// (`reorderdrop`), is named by its `id` in the drop's `ReorderEvent`, and keys its rows by
// strings, the keys a row carries from one list to another. A row list and a nested list are
// refused by their own reorder rules (LLP 1094 §7).
static bool lower_lowerer_check_group(struct lower_lowerer *self, bool virtualized,
                                      struct ast_attr_list attrs, struct ast_node_list children,
                                      const struct types_scope *scope, struct lower_error *error) {
    const struct ast_attr *group = attr_of_name(attrs, TEXT("reorderGroup"));
    if (!group)
        return true;
    if (!virtualized || !attr_of_name(attrs, TEXT("reorderdrop")) || !attr_of_name(attrs, TEXT("id")))
        return error_err(
            TEXT("lower-reorder-group"),
            TEXT("`reorderGroup` joins lists that take a drop: give this `list virtualized=true` a "
                 "`reorderdrop` and an `id`"),
            group->span, error);
    const struct ast_node *each = sole_each(children);
    if (!each)
        return true;
    const struct types_shapes *shapes = &self->types->shapes;
    struct types_ty item = each_item(&each->each.list, scope, shapes);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, each->each.var, each->each.index, item);
    struct types_ty key = {};
    struct type_error ignored;
    if (inference_infer(&each->each.key, &inner, shapes, &key, &ignored) && !types_ty_is_string(&key)
        && types_ty_is_complete(&key))
        return error_err(
            TEXT("lower-reorder-group"),
            format("a grouped list's rows move between lists by their keys, so its `for` is keyed by a "
                   "string, not a {}: key it by the item's string id",
                   types_ty_text(&key)),
            expr_span(&each->each.key), error);
    return true;
}

// collection.rs:1022-1041
struct types_ty_option lower_lowerer_row_key(struct lower_lowerer *self, struct ast_node_list children,
                                             const struct types_scope *scope) {
    const struct ast_node *each = sole_each(children);
    if (!each)
        return (struct types_ty_option){};
    struct types_ty item = each_item(&each->each.list, scope, &self->types->shapes);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, each->each.var, each->each.index, item);
    struct types_ty key = {};
    struct slice_syntax_span_pair probe_error = {};
    if (types_scope_probe(&inner, &each->each.key, &self->types->shapes, &key, &probe_error))
        return (struct types_ty_option){true, key};
    return (struct types_ty_option){};
}

// collection.rs:1044-1107
// A number never names a row keyed by a string (LLP 1010 §6.11).
static bool lower_lowerer_check_row_keys(struct lower_lowerer *self, const struct ast_attr *keep,
                                         struct ast_node_list children, const struct types_scope *scope,
                                         struct lower_error *error) {
    if (!sole_each(children))
        return true;
    const struct types_shapes *shapes = &self->types->shapes;
    struct types_ty bound = {};
    struct type_error ignored;
    bool bound_ok = inference_infer(&keep->value, scope, shapes, &bound, &ignored);
    struct slice_option kept = {};
    const struct types_ty *bound_item = bound_ok ? list_item(&bound) : nullptr;
    if (bound_item)
        kept = bound_item->kind == TYPES_TY_OPTION ? row_kind(bound_item->option) : row_kind(bound_item);
    struct types_ty_option key_ty = lower_lowerer_row_key(self, children, scope);
    struct slice_option keyed = key_ty.some ? row_kind(&key_ty.value) : (struct slice_option){};
    if (slice_is(keep->name, "bind")) {
        const struct types_ty *item = nullptr;
        if (bound_ok && bound.kind == TYPES_TY_OPTION && row_kind(bound.option).some)
            item = bound.option;
        else if (bound_ok)
            item = list_item(bound.kind == TYPES_TY_OPTION ? bound.option : &bound);
        if (!item)
            return error_err(
                TEXT("lower-attr-type"),
                TEXT("List `bind` needs a list of row keys, an optional list of row keys, or an optional "
                     "row key to select one row at a time."),
                keep->span, error);
        if (!keyed.some || !(key_ty.some && checks_can_unify(item, &key_ty.value)))
            return error_err(TEXT("lower-attr-type"),
                             TEXT("Use the row's key type for the keys in the state bound by `bind`."),
                             keep->span, error);
        return true;
    }
    if (kept.some && keyed.some && !slice_equal(kept.value, keyed.value))
        return error_err(
            TEXT("lower-attr-type"),
            format("`keep-mounted` names rows by the `for`'s key, a {}; these keys are {}s and would "
                   "name no row",
                   keyed.value, kept.value),
            keep->span, error);
    return true;
}
