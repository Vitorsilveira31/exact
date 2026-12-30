// contract/types/src/pages.rs
#include "types.h"

// pages.rs:11-28
bool types_shapes_page_cursor(const struct types_shapes *self, const struct resource_pages *pages,
                              struct types_ty *out, struct type_error *error) {
    struct types_ty cursor = {};
    TRY(types_shapes_resolve_value(self, &pages->cursor_ty, TEXT("a pagination cursor"), &cursor, error));
    bool scalar = cursor.kind == TYPES_TY_STRING || cursor.kind == TYPES_TY_BOOL
                  || cursor.kind == TYPES_TY_NUMBER || cursor.kind == TYPES_TY_ENUM
                  || cursor.kind == TYPES_TY_ID || cursor.kind == TYPES_TY_RECORD;
    if (!scalar)
        return sink_err(
            TEXT("type-resource-pages-cursor"),
            format("declare a non-optional scalar or record after `pages {}:`. The request receives an "
                   "optional token.",
                   pages->cursor),
            type_expr_span(&pages->cursor_ty), error);
    struct types_ty optional = {TYPES_TY_OPTION, .option = BOX(types_ty_clone(&cursor))};
    TRY(types_shapes_bounded(self, &optional, type_expr_span(&pages->cursor_ty), error));
    *out = cursor;
    return true;
}

// pages.rs:31-37
struct u32_list pages_indices(const struct ast_component *c) {
    struct u32_list out = {};
    for (uint32_t i = 0; i < c->resources.count; i++)
        if (c->resources.at[i].pages.some)
            PUSH(&out, i);
    return out;
}

// pages.rs:41-49
struct types_scope types_scope_page_args(const struct types_scope *self, const struct resource_pages *pages,
                                         const struct types_ty *cursor) {
    struct types_scope scope = types_scope_clone(self);
    struct types_ty optional = {TYPES_TY_OPTION, .option = BOX(types_ty_clone(cursor))};
    struct slice_ref_types_ty_triple_list params = {};
    PUSH(&params, {pages->cursor, {REF_PARAM, .param = 0}, optional});
    types_scope_push(&scope, params);
    return scope;
}

// pages.rs:52-64
struct types_scope types_scope_page_next(const struct types_scope *self, const struct resource_pages *pages,
                                         const struct types_ty *page, const struct types_ty *cursor) {
    struct types_scope scope = types_scope_clone(self);
    struct slice_ref_types_ty_triple_list params = {};
    PUSH(&params, {pages->page, {REF_PARAM, .param = 0}, types_ty_clone(page)});
    if (pages->prev.some) {
        struct types_ty optional = {TYPES_TY_OPTION, .option = BOX(types_ty_clone(cursor))};
        PUSH(&params, {pages->prev.value, {REF_PARAM, .param = 1}, optional});
    }
    types_scope_push(&scope, params);
    return scope;
}

// pages.rs:66-68
bool types_scope_paginated_resource(const struct types_scope *self, struct slice name) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(self, name);
    if (!found.some || found.value.first.kind != REF_RESOURCE)
        return false;
    uint32_t index = found.value.first.resource;
    EACH (page, self->paginated)
        if (*page == index)
            return true;
    return false;
}

// pages.rs:71-89
bool pages_check_next(const struct resource_pages *pages, const struct types_ty *page,
                      const struct types_scope *scope, const struct types_shapes *shapes,
                      struct type_error *error) {
    struct types_ty cursor = {};
    TRY(types_shapes_page_cursor(shapes, pages, &cursor, error));
    struct types_scope inner = types_scope_page_next(scope, pages, page, &cursor);
    struct types_ty have = {};
    TRY(inference_infer(&pages->next, &inner, shapes, &have, error));
    struct types_ty want = {TYPES_TY_OPTION, .option = BOX(cursor)};
    if (!enums_accepts_expr(&want, &pages->next, &have, &inner, shapes))
        return sink_err(TEXT("type-resource-pages-next"),
                        format("`next` returns `{}`. Return `{}` using `some(token)` or `none` at the end.",
                               types_ty_text(&have), types_ty_text(&want)),
                        expr_span(&pages->next), error);
    return true;
}

// pages.rs:92-101
struct opcode_option pages_page_status(struct slice name) {
    if (slice_is(name, "hasMore"))
        return (struct opcode_option){true, OPCODE_HAS_MORE_RESOURCE};
    if (slice_is(name, "capped"))
        return (struct opcode_option){true, OPCODE_CAPPED_RESOURCE};
    if (slice_is(name, "pendingMore"))
        return (struct opcode_option){true, OPCODE_PENDING_MORE_RESOURCE};
    if (slice_is(name, "failedMore"))
        return (struct opcode_option){true, OPCODE_FAILED_MORE_RESOURCE};
    if (slice_is(name, "failureMore"))
        return (struct opcode_option){true, OPCODE_FAILURE_MORE_RESOURCE};
    return (struct opcode_option){};
}

// pages.rs:103-125
bool pages_check_status(enum opcode op, struct slice name, struct expr_list args, struct syntax_span span,
                        const struct types_scope *scope, struct types_ty *out, struct type_error *error) {
    bool paginated = args.count == 1 && args.at[0].kind == EXPR_IDENT
                     && types_scope_paginated_resource(scope, args.at[0].ident.name);
    if (!paginated)
        return sink_err(TEXT("type-resource-pages-status"),
                        format("pass one resource declared with `pages` to `{}`", name),
                        args.count == 1 ? expr_span(&args.at[0]) : span, error);
    if (op == OPCODE_FAILURE_MORE_RESOURCE) {
        struct types_ty failure = {TYPES_TY_RECORD, .record = TEXT("Failure")};
        *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX(failure)};
    } else {
        *out = (struct types_ty){TYPES_TY_BOOL};
    }
    return true;
}
