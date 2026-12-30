// contract/lower/src/native_typed.rs
#include "lower.h"

static struct type_expr_option native_typed_enum_prop(struct slice decl, const struct types_ty *ty,
                                                      struct syntax_span span);

// `{ key: value }` as JSON, or none when the value is none.
static struct json_option schema_wrap(struct slice key, struct json_option value) {
    if (!value.some)
        return (struct json_option){};
    struct json object = json_object();
    json_set(&object, key, value.value);
    return (struct json_option){true, object};
}

// native_typed.rs:51-53
struct declared_view_option native_typed_declared(struct lower_cx *cx, struct slice tag) {
    struct declared_view *view = slice_declared_view_map_get(cx->declared_views, tag);
    if (!view)
        return (struct declared_view_option){};
    return (struct declared_view_option){true, declared_view_clone(view)};
}

// native_typed.rs:55-57
struct slice_declared_view_map native_typed_declarations(struct lower_cx *cx) {
    return slice_declared_view_map_clone(cx->declared_views);
}

// native_typed.rs:60-69
struct slice_slice_pair_set native_typed_used_views(struct lower_cx *cx, struct ast_node_list nodes) {
    struct slice_slice_pair_set out = {};
    struct slice_syntax_span_pair_list tags = native_module_tags_in(nodes);
    EACH (tag, tags) {
        struct declared_view *view = slice_declared_view_map_get(cx->declared_views, tag->first);
        if (view) {
            struct slice_slice_pair pair = {view->extension, module_sources_authored(view->package)};
            slice_slice_pair_set_add(&out, pair);
        }
    }
    return out;
}

// native_typed.rs:72-80
bool native_typed_declares_prop(struct lower_cx *cx, struct slice tag, struct slice name) {
    struct declared_view *view = slice_declared_view_map_get(cx->declared_views, tag);
    if (!view)
        return false;
    if (slice_starts(view->extension, TEXT("local/"))) {
        return slice_slice_map_has(view->props, name)
               || (view->events && slice_slice_list_map_has(*view->events, name));
    }
    return slice_slice_map_has(view->props, name) && !tags_renamed(name).some;
}

// native_typed.rs:84-92
bool native_typed_names_case(struct slice decl, struct slice value) {
    struct slice text = slice_trim(decl), rest = {}, inner = {};
    if (slice_strip_prefix(text, TEXT("option<"), &rest) && slice_strip_suffix(rest, TEXT(">"), &inner))
        text = inner;
    if (!slice_strip_prefix(text, TEXT("enum<"), &rest) || !slice_strip_suffix(rest, TEXT(">"), &inner))
        return false;
    struct slice_list choices = slice_split(inner, TEXT("|"));
    EACH (choice, choices) {
        if (slice_equal(slice_trim(*choice), value))
            return true;
    }
    return false;
}

// native_typed.rs:96-114
bool native_typed_accepts_prop(struct slice decl, const struct expr *value, const struct types_ty *ty,
                               const struct types_scope *scope, const struct types_shapes *shapes) {
    if (native_view_fits(decl, ty))
        return true;
    if (value->kind == EXPR_STR)
        return native_typed_names_case(decl, value->str.text);
    struct syntax_span span = expr_span(value);
    struct type_expr_option want = native_typed_enum_prop(slice_trim(decl), ty, span);
    if (!want.some)
        return false;
    struct types_ty out = {};
    struct type_error error = {};
    return types_ascribe(ty, value, &want.value, shapes, span, scope, &out, &error);
}

// native_typed.rs:116-150
static struct type_expr_option native_typed_enum_prop(struct slice decl, const struct types_ty *ty,
                                                      struct syntax_span span) {
    struct slice rest = {}, inner = {};
    if (slice_strip_prefix(decl, TEXT("option<"), &rest) && slice_strip_suffix(rest, TEXT(">"), &inner)) {
        if (ty->kind != TYPES_TY_OPTION)
            return native_typed_enum_prop(slice_trim(inner), ty, span);
        struct type_expr_option item = native_typed_enum_prop(slice_trim(inner), ty->option, span);
        if (!item.some)
            return (struct type_expr_option){};
        return (struct type_expr_option){true, {TYPE_EXPR_OPTION, .option = {BOX(item.value), span}}};
    }
    bool bracketed = slice_strip_suffix(decl, TEXT("[]"), &inner);
    if (!bracketed && slice_strip_prefix(decl, TEXT("list<"), &rest))
        bracketed = slice_strip_suffix(rest, TEXT(">"), &inner);
    if (bracketed) {
        const struct types_ty *item;
        if (ty->kind == TYPES_TY_LIST)
            item = ty->list;
        else if (ty->kind == TYPES_TY_BOUNDED_LIST)
            item = ty->bounded_list.item;
        else
            return (struct type_expr_option){};
        struct type_expr_option elem = native_typed_enum_prop(slice_trim(inner), item, span);
        if (!elem.some)
            return (struct type_expr_option){};
        return (struct type_expr_option){true, {TYPE_EXPR_LIST, .list = {BOX(elem.value), span}}};
    }
    struct slice_list_option choices = native_view_cases(decl);
    if (!choices.some)
        return (struct type_expr_option){};
    return (struct type_expr_option){true, {TYPE_EXPR_ENUM, .enum_ = {choices.value, span}}};
}

// native_typed.rs:154-174
struct json_option lower_lowerer_prop_schema(struct lower_lowerer *self, const struct types_ty *ty,
                                             uint32_t depth) {
    if (depth > 16)
        return (struct json_option){};
    switch (ty->kind) {
    case TYPES_TY_ENUM:
    case TYPES_TY_ID:
    case TYPES_TY_NUMBER:
    case TYPES_TY_STRING:
    case TYPES_TY_BOOL:
        return (struct json_option){true, json_u64(0)};
    case TYPES_TY_OPTION:
        return schema_wrap(TEXT("o"), lower_lowerer_prop_schema(self, ty->option, depth + 1));
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST: {
        const struct types_ty *item = ty->kind == TYPES_TY_LIST ? ty->list : ty->bounded_list.item;
        // Only `[]` has an unknown item, and no item is written by its schema.
        if (item->kind == TYPES_TY_UNKNOWN)
            return schema_wrap(TEXT("l"), (struct json_option){true, json_u64(0)});
        return schema_wrap(TEXT("l"), lower_lowerer_prop_schema(self, item, depth + 1));
    }
    case TYPES_TY_RECORD: {
        struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, ty->record);
        if (!fields)
            return (struct json_option){};
        struct json_list rows = {};
        for (uint32_t i = 0; i < fields->count; i++) {
            struct json_option schema = lower_lowerer_prop_schema(self, &fields->at[i].second, depth + 1);
            if (!schema.some)
                return (struct json_option){};
            PUSH(&rows, JSON_LIST(json_text(fields->at[i].first), schema.value));
        }
        return schema_wrap(TEXT("r"), (struct json_option){true, json_array(rows)});
    }
    default:
        return (struct json_option){};
    }
}

// native_typed.rs:177-224
bool lower_lowerer_view_event(struct lower_lowerer *self, struct slice tag, struct slice_list args,
                              bool local, const struct ast_attr *a, const struct types_scope *scope,
                              uint16_t locals, struct event_kind_u32_plan_code_list_triple *out,
                              struct lower_error *error) {
    struct slice event = a->name;
    struct slice_expr_list_size_types_ty_list_tuple target = {};
    if (!lower_lowerer_handler_target(self, a, &target, error))
        return false;
    struct slice name = calls_shown(target.first);
    struct expr_list bound = target.second;
    if (bound.count > target.fourth.count)
        return error_err(TEXT("lower-handler-arity"),
                         format("`{}=` binds more arguments than `{}` takes", event, name), a->span, error);
    struct types_ty_list params = SUBLIST(target.fourth, bound.count, target.fourth.count);
    struct mismatch mismatch = {};
    if (!native_view_check_handler(params, args, local, &mismatch)) {
        if (mismatch.kind == MISMATCH_ARITY)
            return error_err(TEXT("lower-handler-arity"),
                             format("`{}` needs {} more arguments, but `{}` sends {} on `{}` ({})", name,
                                    params.count, tag, args.count, event, slice_join(args, TEXT(", "))),
                             a->span, error);
        return error_err(TEXT("lower-handler-type"),
                         format("`{}` takes `{}` where `{}`'s `{}` carries `{}`", name,
                                types_ty_text(mismatch.argument.type), tag, event, mismatch.argument.name),
                         a->span, error);
    }
    struct plan_code_list codes = {};
    if (!lower_lowerer_handler_args(self, bound, scope, locals, &codes, error))
        return false;
    struct plan_value marker = plan_value_str(format("{}{}", EVENT_MARKER, event));
    PUSH(&codes, plan_builder_constant(&self->b, &marker));
    out->first = EVENT_KIND_MESSAGE;
    out->second = self->actions.at[target.third];
    out->third = codes;
    return true;
}
