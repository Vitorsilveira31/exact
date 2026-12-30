// contract/types/src/account.rs
#include "types.h"

#define RESOURCE TEXT("declare `resource account = exactAccount() as shape Account` in the root component")

static const struct types_ty ACCOUNT_STRING = {.kind = TYPES_TY_STRING};
static const struct types_ty ACCOUNT_BOOL = {.kind = TYPES_TY_BOOL};

// The refusal of a shape that does not declare the public fields of the account.
static struct type_error account_record_required(struct slice name, struct syntax_span span) {
    return type_error_new(TEXT("type-account-shape"),
                          format("`{}` requires a declared record shape with its public fields", name), span);
}

// account.rs:8-23
bool account_partition(const struct ast_file *file, struct type_error *error) {
    struct collection_partition_option partition = {};
    struct collection_decl_list collections = ast_file_collections(file);
    EACH (decl, collections) {
        if (decl->partition.some) {
            partition = decl->partition;
            break;
        }
    }
    if (!partition.some)
        return true;
    EACH (r, file->components.at[0].resources)
        if (slice_is(r->source, "exactAccount"))
            return true;
    return sink_err(TEXT("type-account-partition"), RESOURCE, partition.value.span, error);
}

// account.rs:25-35
bool account_other(struct slice name, struct syntax_span span, struct type_error *error) {
    if (slice_is(name, "exactAccount"))
        return sink_err(TEXT("type-account-resource"), RESOURCE, span, error);
    if (slice_in(name, "exactSignIn", "exactSignOut"))
        return sink_err(TEXT("type-account-send"),
                        format("use `send attempt = {}()` with a declared mutation", name), span, error);
    return true;
}

// account.rs:37-49
bool account_resource(const struct resource_decl *r, const struct types_ty *ty,
                      const struct types_shapes *shapes, struct type_error *error) {
    if (!slice_is(r->source, "exactAccount") || r->args.count || r->each.some || r->pages.some)
        return account_other(r->source, r->span, error);
    if (r->keep)
        return sink_err(TEXT("type-account-keep"), TEXT("remove `keep` from `exactAccount()`"), r->span,
                        error);
    return account_fields(r->source, ty, shapes, r->span, error);
}

// account.rs:51-88
bool account_fields(struct slice name, const struct types_ty *result, const struct types_shapes *shapes,
                    struct syntax_span span, struct type_error *error) {
    if (result->kind != TYPES_TY_RECORD) {
        *error = account_record_required(name, span);
        return false;
    }
    struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(shapes->map, result->record);
    if (!fields) {
        *error = account_record_required(name, span);
        return false;
    }
    bool account = slice_is(name, "exactAccount");
    if (account && !fields->count) {
        *error = account_record_required(name, span);
        return false;
    }
    EACH (field, *fields) {
        const struct types_ty *expected = nullptr;
        if (account) {
            struct type_kind_option kind = sources_account_field(field->first);
            if (kind.some && kind.value == TYPE_KIND_STRING)
                expected = &ACCOUNT_STRING;
        } else if (slice_in(field->first, "code", "message")) {
            expected = &ACCOUNT_STRING;
        } else if (slice_in(field->first, "ok", "retryable")) {
            expected = &ACCOUNT_BOOL;
        }
        if (!expected || !types_ty_equal(expected, &field->second))
            return sink_err(TEXT("type-account-shape"),
                            format("`{}` cannot expose `{}: {}`: secrets never enter Contract values; use "
                                   "only its public fields",
                                   name, field->first, types_ty_text(&field->second)),
                            span, error);
    }
    return true;
}
