// contract/types/src/ids.rs
#include "types.h"

static void types_shapes_mark_id_print(const struct types_shapes *self, struct syntax_span span);

static bool is_list(const struct types_ty *t) {
    return t->kind == TYPES_TY_LIST || t->kind == TYPES_TY_BOUNDED_LIST;
}

static const struct types_ty *list_item(const struct types_ty *t) {
    return t->kind == TYPES_TY_LIST ? t->list : t->bounded_list.item;
}

// ids.rs:14-49
void ids_fmt_ty(const struct types_ty *ty, struct builder *f) {
    switch (ty->kind) {
    case TYPES_TY_ENUM:
        put(f, TEXT("enum<"));
        for (uint32_t i = 0; i < ty->enum_.count; i++) {
            if (i > 0)
                put(f, TEXT(", "));
            put_format(f, "{:?}", ty->enum_.at[i]);
        }
        put(f, TEXT(">"));
        break;
    case TYPES_TY_ID:
        put_format(f, "Id<{}, {}>", ty->id.entity, id_carrier_text(ty->id.carrier));
        break;
    case TYPES_TY_TAGGED_ENUM:
        put(f, ty->tagged_enum);
        break;
    case TYPES_TY_NUMBER:
        put(f, TEXT("number"));
        break;
    case TYPES_TY_STRING:
        put(f, TEXT("string"));
        break;
    case TYPES_TY_BOOL:
        put(f, TEXT("bool"));
        break;
    case TYPES_TY_UNIT:
        put(f, TEXT("unit"));
        break;
    case TYPES_TY_OPTION:
        put(f, TEXT("option<"));
        types_ty_put(f, ty->option);
        put(f, TEXT(">"));
        break;
    case TYPES_TY_LIST:
        types_ty_put(f, ty->list);
        put(f, TEXT("[]"));
        break;
    case TYPES_TY_BOUNDED_LIST:
        types_ty_put(f, ty->bounded_list.item);
        put_format(f, "[{}]", ty->bounded_list.maximum);
        break;
    case TYPES_TY_RECORD:
        put(f, ty->record);
        break;
    case TYPES_TY_ACTION:
        if (!ty->action.some) {
            put(f, TEXT("action"));
            break;
        }
        put(f, TEXT("action("));
        for (uint32_t i = 0; i < ty->action.value.count; i++) {
            if (i > 0)
                put(f, TEXT(", "));
            types_ty_put(f, &ty->action.value.at[i]);
        }
        put(f, TEXT(")"));
        break;
    case TYPES_TY_UNKNOWN:
        put(f, TEXT("?"));
        break;
    }
}

// ids.rs:52-72
bool ids_can_unify_symmetric(const struct types_ty *a, const struct types_ty *b) {
    if ((a->kind == TYPES_TY_STRING && b->kind == TYPES_TY_ENUM)
        || (a->kind == TYPES_TY_ENUM && b->kind == TYPES_TY_STRING)
        || (a->kind == TYPES_TY_ENUM && b->kind == TYPES_TY_ENUM))
        return true;
    if (a->kind == TYPES_TY_ID && b->kind == TYPES_TY_ID && slice_equal(a->id.entity, b->id.entity)
        && a->id.carrier != b->id.carrier)
        return true;
    if (a->kind == TYPES_TY_UNKNOWN || b->kind == TYPES_TY_UNKNOWN)
        return true;
    if (a->kind == TYPES_TY_OPTION && b->kind == TYPES_TY_OPTION)
        return ids_can_unify_symmetric(a->option, b->option);
    if (is_list(a) && is_list(b))
        return ids_can_unify_symmetric(list_item(a), list_item(b));
    if (a->kind == TYPES_TY_ACTION && b->kind == TYPES_TY_ACTION && (!a->action.some || !b->action.some))
        return true;
    if (a->kind == TYPES_TY_ACTION && b->kind == TYPES_TY_ACTION) {
        if (a->action.value.count != b->action.value.count)
            return false;
        for (uint32_t i = 0; i < a->action.value.count; i++)
            if (!ids_can_unify_symmetric(&a->action.value.at[i], &b->action.value.at[i]))
                return false;
        return true;
    }
    return types_ty_equal(a, b);
}

// ids.rs:108-144
struct types_ty_option ids_unify_ty(const struct types_ty *a, const struct types_ty *b) {
    if ((a->kind == TYPES_TY_STRING && b->kind == TYPES_TY_ENUM)
        || (a->kind == TYPES_TY_ENUM && b->kind == TYPES_TY_STRING))
        return (struct types_ty_option){true, {.kind = TYPES_TY_STRING}};
    if (a->kind == TYPES_TY_ID && b->kind == TYPES_TY_ID && slice_equal(a->id.entity, b->id.entity)
        && a->id.carrier != b->id.carrier)
        return (struct types_ty_option){true, {.kind = TYPES_TY_ID, .id = {a->id.entity, ID_CARRIER_STRING}}};
    if (a->kind == TYPES_TY_ENUM && b->kind == TYPES_TY_ENUM) {
        struct slice_list values = slice_list_clone(a->enum_);
        for (uint32_t i = 0; i < b->enum_.count; i++)
            if (!slice_list_has(values, b->enum_.at[i]))
                PUSH(&values, b->enum_.at[i]);
        return (struct types_ty_option){true, {.kind = TYPES_TY_ENUM, .enum_ = values}};
    }
    if (a->kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){true, types_ty_clone(b)};
    if (b->kind == TYPES_TY_UNKNOWN)
        return (struct types_ty_option){true, types_ty_clone(a)};
    if (a->kind == TYPES_TY_OPTION && b->kind == TYPES_TY_OPTION) {
        struct types_ty_option t = types_ty_unify(a->option, b->option);
        if (!t.some)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, {.kind = TYPES_TY_OPTION, .option = BOX(t.value)}};
    }
    if (a->kind == TYPES_TY_BOUNDED_LIST && b->kind == TYPES_TY_BOUNDED_LIST) {
        struct types_ty_option t = types_ty_unify(a->bounded_list.item, b->bounded_list.item);
        if (!t.some)
            return (struct types_ty_option){};
        uint32_t n = a->bounded_list.maximum, m = b->bounded_list.maximum;
        return (struct types_ty_option){
            true, {.kind = TYPES_TY_BOUNDED_LIST, .bounded_list = {BOX(t.value), n > m ? n : m}}};
    }
    if (is_list(a) && is_list(b)) {
        struct types_ty_option t = types_ty_unify(list_item(a), list_item(b));
        if (!t.some)
            return (struct types_ty_option){};
        return (struct types_ty_option){true, {.kind = TYPES_TY_LIST, .list = BOX(t.value)}};
    }
    if (a->kind == TYPES_TY_ACTION && b->kind == TYPES_TY_ACTION) {
        if (!a->action.some)
            return (struct types_ty_option){true, types_ty_clone(b)};
        if (!b->action.some)
            return (struct types_ty_option){true, types_ty_clone(a)};
        if (a->action.value.count == b->action.value.count) {
            struct types_ty_list params = {};
            for (uint32_t i = 0; i < a->action.value.count; i++) {
                struct types_ty_option t = types_ty_unify(&a->action.value.at[i], &b->action.value.at[i]);
                if (!t.some)
                    return (struct types_ty_option){};
                PUSH(&params, t.value);
            }
            return (struct types_ty_option){true, {.kind = TYPES_TY_ACTION, .action = {true, params}}};
        }
    }
    if (types_ty_equal(a, b))
        return (struct types_ty_option){true, types_ty_clone(a)};
    return (struct types_ty_option){};
}

// ids.rs:147-162
bool ids_matches_roster_ty(const struct types_ty *ty, struct slice spec) {
    if (slice_is(spec, "number"))
        return ty->kind == TYPES_TY_NUMBER;
    if (slice_is(spec, "number | string"))
        return ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_ENUM;
    if (slice_is(spec, "string"))
        return ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_ENUM;
    if (slice_is(spec, "bool"))
        return ty->kind == TYPES_TY_BOOL;
    if (slice_is(spec, "any"))
        return ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_ENUM
               || ty->kind == TYPES_TY_BOOL || is_list(ty);
    if (slice_is(spec, "list<number>"))
        return is_list(ty)
               && (list_item(ty)->kind == TYPES_TY_NUMBER || list_item(ty)->kind == TYPES_TY_UNKNOWN);
    struct types_ty want = ids_from_roster_ty(spec);
    return types_ty_equal(ty, &want) && ty->kind != TYPES_TY_UNKNOWN;
}

// ids.rs:165-180
struct types_ty ids_from_roster_ty(struct slice spec) {
    if (slice_is(spec, "number"))
        return (struct types_ty){TYPES_TY_NUMBER};
    if (slice_is(spec, "string"))
        return (struct types_ty){TYPES_TY_STRING};
    if (slice_is(spec, "bool"))
        return (struct types_ty){TYPES_TY_BOOL};
    if (slice_in(spec, "Router", "Entry", "Geometry", "SharedFiles"))
        return (struct types_ty){TYPES_TY_RECORD, .record = spec};
    if (slice_is(spec, "list<Grapheme>"))
        return (struct types_ty){TYPES_TY_LIST,
                                 .list = BOX((struct types_ty){TYPES_TY_RECORD, .record = TEXT("Grapheme")})};
    if (slice_is(spec, "list<Entry>"))
        return (struct types_ty){TYPES_TY_LIST,
                                 .list = BOX((struct types_ty){TYPES_TY_RECORD, .record = TEXT("Entry")})};
    if (slice_is(spec, "list<string>"))
        return (struct types_ty){TYPES_TY_LIST, .list = BOX((struct types_ty){TYPES_TY_STRING})};
    if (slice_is(spec, "list<number>"))
        return (struct types_ty){TYPES_TY_LIST, .list = BOX((struct types_ty){TYPES_TY_NUMBER})};
    if (slice_is(spec, "option<string>"))
        return (struct types_ty){TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_STRING})};
    if (slice_is(spec, "option<number>"))
        return (struct types_ty){TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_NUMBER})};
    if (slice_is(spec, "option<ScrollMetrics>"))
        return (struct types_ty){TYPES_TY_OPTION, .option = BOX((struct types_ty){
                                                      TYPES_TY_RECORD, .record = TEXT("ScrollMetrics")})};
    return (struct types_ty){TYPES_TY_UNKNOWN};
}

// ids.rs:183-190
bool ids_contains(const struct types_ty *t) {
    switch (t->kind) {
    case TYPES_TY_ID:
        return true;
    case TYPES_TY_OPTION:
        return ids_contains(t->option);
    case TYPES_TY_LIST:
        return ids_contains(t->list);
    case TYPES_TY_BOUNDED_LIST:
        return ids_contains(t->bounded_list.item);
    case TYPES_TY_ACTION:
        for (uint32_t i = 0; t->action.some && i < t->action.value.count; i++)
            if (ids_contains(&t->action.value.at[i]))
                return true;
        return false;
    default:
        return false;
    }
}

// ids.rs:193-218
bool ids_infer_parse_id(struct slice entity, enum id_carrier carrier, const struct expr *expr,
                        const struct types_scope *scope, const struct types_shapes *shapes,
                        struct types_ty *out, struct type_error *error) {
    struct types_ty have;
    TRY(inference_infer(expr, scope, shapes, &have, error));
    if (have.kind == TYPES_TY_UNKNOWN) {
        *out = (struct types_ty){TYPES_TY_ID, .id = {entity, carrier}};
        return true;
    }
    bool ok = carrier == ID_CARRIER_STRING ? types_ty_is_string(&have) : have.kind == TYPES_TY_NUMBER;
    if (!ok)
        return sink_err(
            TEXT("type-id-parse"),
            format("`parseId<{}, {}>` expects `{}`, given `{}`: pass a `{}` value or declare the matching "
                   "carrier",
                   entity, id_carrier_text(carrier), id_carrier_text(carrier), types_ty_text(&have),
                   id_carrier_text(carrier)),
            expr_span(expr), error);
    *out = (struct types_ty){TYPES_TY_ID, .id = {entity, carrier}};
    return true;
}

// ids.rs:221-246
bool ids_infer_format_id(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                         const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-arity"),
                        format("`formatId` takes 1 argument (`Id<T>`), given {}", args.count), span, error);
    const struct expr *arg = &args.at[0];
    struct types_ty have;
    TRY(inference_infer(arg, scope, shapes, &have, error));
    if (have.kind == TYPES_TY_ID || have.kind == TYPES_TY_UNKNOWN) {
        *out = (struct types_ty){TYPES_TY_STRING};
        return true;
    }
    return sink_err(TEXT("type-argument"),
                    format("`formatId` expects an `Id<T>`, given `{}`", types_ty_text(&have)), expr_span(arg),
                    error);
}

// ids.rs:250-254
// Record that the expression at `span` widens `Id<T, number>` to string.
static void types_shapes_mark_id_print(const struct types_shapes *self, struct syntax_span span) {
    syntax_span_set_add(self->id_prints, span);
}

// ids.rs:263-296
bool ids_check_eq(const struct types_ty *ta, const struct types_ty *tb, struct syntax_span a_span,
                  struct syntax_span b_span, struct syntax_span span, const struct types_shapes *shapes,
                  struct type_error *error) {
    if (ta->kind == TYPES_TY_ID && tb->kind == TYPES_TY_ID && slice_equal(ta->id.entity, tb->id.entity)) {
        if (ta->id.carrier == ID_CARRIER_NUMBER && tb->id.carrier == ID_CARRIER_STRING)
            types_shapes_mark_id_print(shapes, a_span);
        else if (ta->id.carrier == ID_CARRIER_STRING && tb->id.carrier == ID_CARRIER_NUMBER)
            types_shapes_mark_id_print(shapes, b_span);
        return true;
    }
    if (ta->kind == TYPES_TY_ID && tb->kind == TYPES_TY_ID)
        return sink_err(
            TEXT("type-id-mismatch"),
            format("cannot compare `{}` with `{}`: `Id<{}>` and `Id<{}>` identify different entities",
                   types_ty_text(ta), types_ty_text(tb), ta->id.entity, tb->id.entity),
            span, error);
    if (ta->kind == TYPES_TY_ID || tb->kind == TYPES_TY_ID) {
        const struct types_ty *id = ta->kind == TYPES_TY_ID ? ta : tb;
        const struct types_ty *other = ta->kind == TYPES_TY_ID ? tb : ta;
        return sink_err(
            TEXT("type-id-raw"),
            format("cannot compare `{}` with `{}`: wrap the raw `{}` with `parseId<{}, {}>(...)` or "
                   "format the id with `formatId(...)`",
                   types_ty_text(ta), types_ty_text(tb), types_ty_text(other), id->id.entity,
                   id_carrier_text(id->id.carrier)),
            span, error);
    }
    return true;
}

// ids.rs:300-324
struct slice ids_mismatch_hint(const struct types_ty *want, const struct types_ty *have) {
    if (want->kind == TYPES_TY_ID && have->kind == TYPES_TY_ID && want->id.carrier == ID_CARRIER_NUMBER
        && have->id.carrier == ID_CARRIER_STRING && slice_equal(want->id.entity, have->id.entity))
        return format(
            "; cannot implicitly pass string-carried `Id<{}, string>` where number-carried "
            "`Id<{}, number>` is expected: change the site to `Id<{}, string>` or parse explicitly with "
            "`parseNumber(formatId(...))` and `parseId<{}, number>(...)`",
            want->id.entity, want->id.entity, want->id.entity, want->id.entity);
    if (want->kind == TYPES_TY_ID && have->kind == TYPES_TY_ID
        && !slice_equal(want->id.entity, have->id.entity))
        return format("; `Id<{}>` and `Id<{}>` identify different entities", have->id.entity,
                      want->id.entity);
    if (want->kind == TYPES_TY_ID)
        return format("; convert raw `{}` explicitly with `parseId<{}, {}>(...)`", types_ty_text(have),
                      want->id.entity, id_carrier_text(want->id.carrier));
    if (have->kind == TYPES_TY_ID && types_ty_is_string(want))
        return TEXT("; format an opaque `Id<T>` explicitly with `formatId(...)`");
    if (want->kind == TYPES_TY_STRING && have->kind == TYPES_TY_RECORD && slice_is(have->record, "Picked"))
        return TEXT("; to get the file's path, add `.path`");
    if (want->kind == TYPES_TY_LIST && have->kind == TYPES_TY_LIST && want->list->kind == TYPES_TY_STRING
        && have->list->kind == TYPES_TY_RECORD && slice_is(have->list->record, "Picked"))
        return TEXT("; to get each file's path, add `.map(f => f.path)`");
    return TEXT("");
}

// ids.rs:329-331
const struct expr *ids_value(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_is(a->name, "value"))
            return &a->value;
    }
    return nullptr;
}

// ids.rs:336-342
struct types_ty ids_choice_ty(struct ast_attr_list attrs, const struct types_scope *scope,
                              const struct types_shapes *shapes) {
    const struct expr *value = ids_value(attrs);
    if (!value)
        return (struct types_ty){TYPES_TY_STRING};
    struct types_ty have;
    struct type_error ignored = {};
    if (!inference_infer(value, scope, shapes, &have, &ignored))
        return (struct types_ty){TYPES_TY_UNKNOWN};
    if (have.kind == TYPES_TY_ID)
        return (struct types_ty){TYPES_TY_ID, .id = {have.id.entity, ID_CARRIER_STRING}};
    if (have.kind == TYPES_TY_UNKNOWN)
        return (struct types_ty){TYPES_TY_UNKNOWN};
    return (struct types_ty){TYPES_TY_STRING};
}

// ids.rs:347-362
void ids_check_select(struct ast_attr_list attrs, struct ast_node_list children,
                      const struct types_scope *scope, const struct types_shapes *shapes,
                      struct sink_sink *sink) {
    struct types_ty ty =
        controls_select_multiple(TEXT("select"), attrs)
            ? (struct types_ty){TYPES_TY_LIST, .list = BOX((struct types_ty){TYPES_TY_STRING})}
            : ids_choice_ty(attrs, scope, shapes);
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {IDS_CHOICE, {.kind = REF_LOCAL, .local = 0}, ty});
    types_scope_push(&inner, names);
    checks_check_view(children, &inner, shapes, sink);
}

// ids.rs:366-415
bool ids_check_option(struct ast_attr_list attrs, struct syntax_span span, const struct types_scope *scope,
                      const struct types_shapes *shapes, struct type_error *error) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, IDS_CHOICE);
    if (!found.some)
        return true;
    const struct types_ty *want = found.value.second;
    const struct expr *value = ids_value(attrs);
    if (!value) {
        if (want->kind == TYPES_TY_ID)
            return sink_err(
                TEXT("type-id-raw"),
                format("give this `option` a `value` of type `{}`, as its `select` has: without one, its "
                       "value is its text",
                       types_ty_text(want)),
                span, error);
        return true;
    }
    struct types_ty have;
    struct type_error ignored = {};
    if (!inference_infer(value, scope, shapes, &have, &ignored))
        return true;
    if (want->kind == TYPES_TY_ID && !checks_can_unify(want, &have))
        return sink_err(have.kind == TYPES_TY_ID ? TEXT("type-id-mismatch") : TEXT("type-id-raw"),
                        format("this `option`'s `value` is `{}`, but its `select` chooses `{}`{}",
                               types_ty_text(&have), types_ty_text(want), ids_mismatch_hint(want, &have)),
                        expr_span(value), error);
    if (want->kind == TYPES_TY_LIST && have.kind == TYPES_TY_ID)
        return sink_err(
            TEXT("type-id-raw"),
            format("this `option`'s `value` is `{}`, but a `select multiple` hands its action strings: "
                   "write `formatId(...)` here",
                   types_ty_text(&have)),
            expr_span(value), error);
    if (want->kind == TYPES_TY_STRING && have.kind == TYPES_TY_ID)
        return sink_err(
            TEXT("type-id-raw"),
            format("this `option`'s `value` is `{}`, but its `select` has no `Id<{}>` value: give the "
                   "`select` one, or write `formatId(...)` here",
                   types_ty_text(&have), have.id.entity),
            expr_span(value), error);
    return true;
}

// ids.rs:418-426
struct type_error_option ids_refuse_op(struct slice what, const struct types_ty *ta,
                                       const struct types_ty *tb, struct syntax_span span) {
    if (ta->kind != TYPES_TY_ID && tb->kind != TYPES_TY_ID)
        return (struct type_error_option){};
    return (struct type_error_option){
        true,
        type_error_new(
            TEXT("type-id-op"),
            format("{} is not allowed on opaque `Id<T>` (given `{}` and `{}`): `Id<T>` admits only `==`, "
                   "`!=`, keying, `path(...)`, and explicit `formatId(...)`",
                   what, types_ty_text(ta), types_ty_text(tb)),
            span),
    };
}
