// contract/lower/src/pages.rs
#include "lower.h"

// pages.rs:8-37
bool lower_lowerer_lower_pages(struct lower_lowerer *self, uint32_t resource, struct slice name,
                               const struct resource_pages *pages, const struct types_ty *cursor,
                               const struct types_scope *scope, struct lower_error *error) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (!found.some || found.value.first.kind != REF_RESOURCE
        || found.value.second->kind != TYPES_TY_BOUNDED_LIST)
        return error_err(TEXT("lower-pages-type"), TEXT("declare a bounded page resource"), pages->span,
                         error);
    const struct types_ty *page = found.value.second->bounded_list.item;
    struct types_scope next_scope = types_scope_page_next(scope, pages, page, cursor);
    struct plan_code next = {};
    TRY(lower_lowerer_expr_code(self, &pages->next, &next_scope, 0, &next, error));
    struct asm_ key = {};
    struct slice query_error = {};
    if (!bytecode_page_query_key(plan_builder_plan(&self->b), resource, next, &key, &query_error))
        return error_err(
            TEXT("lower-pages-input"),
            TEXT("use pure page expressions with in-scope parameters. Read `sharedFiles` in a derive "
                 "so its value participates in the query key"),
            pages->span, error);
    struct plan_code key_code = plan_builder_code(&self->b, key);
    uint32_t cursor_ty = 0;
    TRY(lower_lowerer_ty_id(self, cursor, &cursor_ty, error));
    plan_builder_resource_pages(&self->b, resource, cursor_ty, key_code, next, pages->max_pages);
    return true;
}
