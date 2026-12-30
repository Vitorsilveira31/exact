// contract/types/src/routes_pages.rs
#include "types.h"

static struct slice_option pages_first_impure_ident(const struct expr *expr,
                                                    const struct types_scope *root_scope);
static struct slice_option pages_impure_walk(const struct expr *e, const struct types_scope *root_scope,
                                             struct slice_list *bound);
static bool pages_all_digits(struct slice a);

// routes_pages.rs:11-22
bool pages_is_external_pages_call(const struct expr *expr, const struct types_shapes *shapes) {
    if (expr->kind != EXPR_CALL)
        return false;
    struct slice name = expr->call.name;
    return !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name)
           && !slice_types_ty_u8_list_pair_map_has(shapes->static_data, name)
           && !slice_slice_types_ty_pair_list_map_has(shapes->map, name)
           && !slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes->tagged_enums, name)
           && !shadows_stdlib_reserves_name(name) && !slice_list_has(STATUS_CALLS, name)
           && !slice_in(name, "path", "t", "formatId");
}

// routes_pages.rs:27-117
bool pages_source(const struct route_decl *row, const struct ast_attr *field, struct component_types *ct,
                  const struct types_scope *root_scope, const struct types_shapes *shapes,
                  struct type_error *error) {
    size_t params = 0;
    EACH (segment, slice_split(row->pattern, TEXT("/"))) {
        if (slice_starts(*segment, TEXT(":")))
            params++;
    }
    if (params != 1)
        return sink_err(
            TEXT("type-route-pages"),
            format("`pages=` lists the values of one parameter; route `{}` has {}", row->name, params),
            field->span, error);
    struct types_ty text = {.kind = TYPES_TY_STRING};
    struct types_ty expected = {.kind = TYPES_TY_LIST, .list = BOX(text)};
    if (pages_is_external_pages_call(&field->value, shapes)) {
        struct slice source = field->value.call.name;
        struct expr_list args = field->value.call.args;
        struct types_ty_list param_tys = {};
        for (uint32_t i = 0; i < args.count; i++) {
            const struct expr *arg = &args.at[i];
            struct types_ty ty = {};
            switch (arg->kind) {
            case EXPR_NUMBER:
                ty.kind = TYPES_TY_NUMBER;
                break;
            case EXPR_STR:
                ty.kind = TYPES_TY_STRING;
                break;
            case EXPR_BOOL:
                ty.kind = TYPES_TY_BOOL;
                break;
            default:
                return sink_err(TEXT("type-route-pages"),
                                format("`pages=`'s arguments are values, asked once (route `{}`)", row->name),
                                expr_span(arg), error);
            }
            struct types_ty_option declared = declared_argument(arg, i, source, &ty, root_scope, shapes);
            PUSH(&param_tys, declared.some ? declared.value : ty);
        }
        TRY(account_other(source, field->span, error));
        return types_record_source(ct, source, param_tys, expected, field->span, error);
    }

    // Pure compile-time `pages=<expr>` (`LLP 1235` D1): check in empty top-level pure scope
    // (`data`, `fn`, `shape`, `enum`, stdlib — never component `state`, `derive`, `resource`,
    // `mutation`, or router `nav`).
    struct types_scope pure_scope = types_scope_default();
    struct types_ty ty = {};
    struct type_error infer_error = {};
    if (!inference_infer(&field->value, &pure_scope, shapes, &ty, &infer_error)) {
        if (!slice_is(infer_error.id, "type-unknown-name")) {
            *error = infer_error;
            return false;
        }
        struct slice_option impure = pages_first_impure_ident(&field->value, root_scope);
        if (impure.some)
            return sink_err(
                TEXT("type-route-pages-impure"),
                format("`pages=` on route `{}` cannot read component member `{}`: `pages=` must be a "
                       "pure compile-time expression over literals, `data`, `fn`, and stdlib",
                       row->name, impure.value),
                infer_error.span, error);
        *error = infer_error;
        return false;
    }
    bool ok = false;
    if (ty.kind == TYPES_TY_LIST || ty.kind == TYPES_TY_BOUNDED_LIST) {
        const struct types_ty *elem = ty.kind == TYPES_TY_LIST ? ty.list : ty.bounded_list.item;
        ok = elem->kind == TYPES_TY_STRING || elem->kind == TYPES_TY_ENUM || elem->kind == TYPES_TY_UNKNOWN;
    }
    if (!ok)
        return sink_err(TEXT("type-route-pages"),
                        format("`pages=` on route `{}` must have type `{}`, given `{}`", row->name,
                               types_ty_text(&expected), types_ty_text(&ty)),
                        expr_span(&field->value), error);
    return true;
}

// routes_pages.rs:119-137
static struct slice_option pages_first_impure_ident(const struct expr *expr,
                                                    const struct types_scope *root_scope) {
    struct slice_list bound = {};
    return pages_impure_walk(expr, root_scope, &bound);
}

// The walk of `pages_first_impure_ident`: `bound` holds the names bound over `e`.
static struct slice_option pages_impure_walk(const struct expr *e, const struct types_scope *root_scope,
                                             struct slice_list *bound) {
    if (e->kind == EXPR_IDENT && !slice_list_has(*bound, e->ident.name)
        && types_scope_lookup(root_scope, e->ident.name).some)
        return (struct slice_option){true, e->ident.name};
    struct expr_ref_binds_pair_list children = expr_scoped_operands(e);
    EACH (child, children) {
        uint32_t start = bound->count;
        EACH (name, child->second.names)
            PUSH(bound, *name);
        if (child->second.index.some)
            PUSH(bound, child->second.index.value);
        struct slice_option hit = pages_impure_walk(child->first, root_scope, bound);
        if (hit.some)
            return hit;
        bound->count = start;
    }
    return (struct slice_option){};
}

// routes_pages.rs:140-200
bool pages_validate_typed_param(struct slice raw, const struct route_param_kind_ast *kind,
                                const struct ast_file *file, struct slice *error) {
    switch (kind->kind) {
    case ROUTE_PARAM_KIND_AST_TEXT:
        return true;
    case ROUTE_PARAM_KIND_AST_SAFE_UINT: {
        if (!raw.length || !pages_all_digits(raw)) {
            *error = TEXT("expected non-negative safe integer (`uint`)");
            return false;
        }
        if (raw.length > 1 && raw.at[0] == '0') {
            *error = TEXT("`uint` parameter cannot have leading zeroes");
            return false;
        }
        uint64_t n = 0;
        if (!slice_u64(raw, &n)) {
            *error = TEXT("expected non-negative safe integer (`uint`)");
            return false;
        }
        if (n > 9007199254740991) {
            *error = TEXT("exceeds JavaScript safe integer maximum (`2^53 - 1`)");
            return false;
        }
        return true;
    }
    case ROUTE_PARAM_KIND_AST_SAFE_INT: {
        struct slice digits = raw;
        if (slice_starts(raw, TEXT("-")))
            digits = slice_from(raw, 1);
        if (!digits.length || !pages_all_digits(digits) || slice_is(raw, "-0")
            || (digits.length > 1 && digits.at[0] == '0')) {
            *error = TEXT("expected canonical safe integer (`int`)");
            return false;
        }
        int64_t n = 0;
        if (!slice_i64(raw, &n)) {
            *error = TEXT("expected canonical safe integer (`int`)");
            return false;
        }
        if (n < -9007199254740991 || n > 9007199254740991) {
            *error = TEXT("exceeds JavaScript safe integer range (`-(2^53-1)..=(2^53-1)`)");
            return false;
        }
        return true;
    }
    case ROUTE_PARAM_KIND_AST_BOOL:
        if (slice_in(raw, "true", "false"))
            return true;
        *error = TEXT("expected `true` or `false` (`bool`)");
        return false;
    case ROUTE_PARAM_KIND_AST_ENUM: {
        struct slice_list allowed = {};
        EACH (e, file->enums) {
            if (slice_equal(e->name, kind->enum_)) {
                EACH (variant, e->variants)
                    PUSH(&allowed, variant->name);
                break;
            }
        }
        if (slice_list_has(allowed, raw))
            return true;
        *error = format("not a variant of enum `{}` (expected one of: {})", kind->enum_,
                        slice_join(allowed, TEXT(", ")));
        return false;
    }
    }
    UNREACHABLE("route parameter kind");
}

// Whether every byte of `a` is an ASCII digit (true for the empty text, as `Iterator::all` is).
static bool pages_all_digits(struct slice a) {
    for (uint32_t i = 0; i < a.length; i++)
        if (!is_ascii_digit(a.at[i]))
            return false;
    return true;
}
