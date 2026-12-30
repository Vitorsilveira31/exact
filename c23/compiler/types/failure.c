// contract/types/src/failure.rs
#include "types.h"

// A refusal, as the sink records it.
static struct types_ty_type_error_result_option failure_refuse(struct slice id, struct slice message,
                                                               struct syntax_span span) {
    struct type_error error = {};
    sink_err(id, message, span, &error);
    return (struct types_ty_type_error_result_option){true, {.ok = false, .error = error}};
}

// failure.rs:25-33
struct status_ref_option types_scope_status_ref(const struct types_scope *self, struct slice name,
                                                struct syntax_span span, const struct types_shapes *shapes) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(self, name);
    if (found.some) {
        const struct ref *r = &found.value.first;
        if (r->kind == REF_RESOURCE)
            return (struct status_ref_option){true, {.kind = STATUS_REF_RESOURCE, .resource = r->resource}};
        if (r->kind == REF_MUTATION)
            return (struct status_ref_option){true, {.kind = STATUS_REF_MUTATION, .mutation = r->mutation}};
        return (struct status_ref_option){};
    }
    if (types_scope_component(self).length == 0 || !shapes->collections)
        return (struct status_ref_option){};
    return collections_status(shapes->collections, name, span);
}

// failure.rs:39-48
void failure_declare(struct types_shapes *shapes) {
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("Failure"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("code"), {.kind = TYPES_TY_STRING}},
                {TEXT("message"), {.kind = TYPES_TY_STRING}}, {TEXT("reason"), {.kind = TYPES_TY_STRING}}));
}

// failure.rs:54-107
struct types_ty_type_error_result_option failure_check(struct slice name, struct expr_list args,
                                                       struct syntax_span span,
                                                       const struct types_scope *scope,
                                                       const struct types_shapes *shapes) {
    struct opcode_option page = pages_page_status(name);
    if (page.some) {
        struct types_ty out = {};
        struct type_error error = {};
        if (pages_check_status(page.value, name, args, span, scope, &out, &error))
            return (struct types_ty_type_error_result_option){true, {.ok = true, .value = out}};
        return (struct types_ty_type_error_result_option){true, {.ok = false, .error = error}};
    }
    struct slice id = {};
    struct types_ty answer = {.kind = TYPES_TY_BOOL};
    if (slice_is(name, "pending"))
        id = TEXT("type-pending-argument");
    else if (slice_is(name, "current"))
        id = TEXT("type-current-argument");
    else if (slice_is(name, "failed"))
        id = TEXT("type-failed-argument");
    else if (slice_is(name, "failure")) {
        id = TEXT("type-failure-argument");
        struct types_ty record = {.kind = TYPES_TY_RECORD, .record = TEXT("Failure")};
        answer = (struct types_ty){.kind = TYPES_TY_OPTION, .option = BOX(record)};
    } else
        return (struct types_ty_type_error_result_option){};
    const struct slice what = slice_is(name, "current") ? TEXT("resource") : TEXT("resource or mutation");
    if (slice_is(name, "pending") && args.count == 2 && args.at[0].kind == EXPR_IDENT) {
        const struct slice target = args.at[0].ident.name;
        const struct expr *key = &args.at[1];
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (found.some && found.value.first.kind == REF_MUTATION) {
            const struct types_ty *expected =
                size_types_ty_map_get(*scope->send_keys, found.value.first.mutation);
            if (!expected)
                return failure_refuse(
                    id,
                    format("Use `pending({})` or supply `key=` on every parallel send to `{}`.", target,
                           target),
                    expr_span(key));
            struct types_ty out = {};
            struct type_error error = {};
            if (mutations_check_key(target, key, expected, scope, shapes, &out, &error))
                return (struct types_ty_type_error_result_option){true, {.ok = true, .value = answer}};
            return (struct types_ty_type_error_result_option){true, {.ok = false, .error = error}};
        }
    }
    if (args.count != 1 || args.at[0].kind != EXPR_IDENT)
        return failure_refuse(id, format("`{}(x)` names one {}", name, what), span);
    const struct slice target = args.at[0].ident.name;
    const struct syntax_span tspan = args.at[0].ident.span;
    const struct status_ref_option status = types_scope_status_ref(scope, target, tspan, shapes);
    if (status.some
        && (status.value.kind == STATUS_REF_RESOURCE || status.value.kind == STATUS_REF_COLLECTION))
        return (struct types_ty_type_error_result_option){true, {.ok = true, .value = answer}};
    if (status.some && (status.value.kind == STATUS_REF_MUTATION || status.value.kind == STATUS_REF_WRITE)
        && !slice_is(name, "current"))
        return (struct types_ty_type_error_result_option){true, {.ok = true, .value = answer}};
    if (status.some && status.value.kind == STATUS_REF_WRITE)
        return failure_refuse(
            id, format("`{}` names a write; read `pending({})` or `failed({})`", target, target, target),
            tspan);
    if (!status.some && !types_scope_lookup(scope, target).some && shapes->collections
        && collections_foreign_result(shapes->collections, types_scope_component(scope), target, tspan))
        return failure_refuse(id,
                              format("`{}` names a write in another file; read the write status in the file "
                                     "of the action that writes",
                                     target),
                              tspan);
    return failure_refuse(id, format("`{}` is not a {}", target, what), tspan);
}
