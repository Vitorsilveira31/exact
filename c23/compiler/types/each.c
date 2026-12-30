// contract/types/src/each.rs
#include "types.h"

// each.rs:13-75
struct types_scope_option_type_error_list_pair each_args_scope(const struct resource_decl *r,
                                                               const struct types_scope *scope,
                                                               const struct types_shapes *shapes) {
    if (r->pages.some) {
        struct types_ty cursor = {};
        struct type_error error = {};
        struct type_error_list errors = {};
        if (!types_shapes_page_cursor(shapes, &r->pages.value, &cursor, &error)) {
            cursor = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
            PUSH(&errors, error);
        }
        return (struct types_scope_option_type_error_list_pair){
            {true, types_scope_page_args(scope, &r->pages.value, &cursor)}, errors};
    }
    if (!r->each.some)
        return (struct types_scope_option_type_error_list_pair){};

    const struct resource_each *each = &r->each.value;
    struct type_error_list errors = {};
    struct types_ty list = {};
    struct type_error error = {};
    struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
    if (!inference_infer(&each->list, scope, shapes, &list, &error)) {
        PUSH(&errors, error);
    } else if (list.kind == TYPES_TY_LIST || list.kind == TYPES_TY_BOUNDED_LIST) {
        const struct types_ty *element = list.kind == TYPES_TY_LIST ? list.list : list.bounded_list.item;
        if (types_ty_is_complete(element))
            item = *element;
        else
            PUSH(&errors,
                 type_error_new(
                     TEXT("type-cannot-infer"),
                     format("cannot infer what `{}` holds: a resource over a list needs a typed list",
                            each->item),
                     expr_span(&each->list)));
    } else {
        PUSH(&errors, type_error_dependent_if(type_error_new(TEXT("type-resource-for-list"),
                                                             format("`{}`'s `for` needs a list, given `{}`",
                                                                    r->name, types_ty_text(&list)),
                                                             expr_span(&each->list)),
                                              list.kind == TYPES_TY_UNKNOWN));
    }

    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {each->item, {.kind = REF_PARAM, .param = 0}, types_ty_clone(&item)});
    types_scope_push(&inner, names);

    struct types_ty key = {};
    struct syntax_span key_span = each->span;
    struct type_error key_error = {};
    bool key_ok = true;
    if (each->key.some) {
        key_ok = inference_infer(&each->key.value, &inner, shapes, &key, &key_error);
        key_span = expr_span(&each->key.value);
    } else {
        key = item;
    }
    if (!key_ok) {
        PUSH(&errors, key_error);
    } else {
        switch (key.kind) {
        case TYPES_TY_STRING:
        case TYPES_TY_ENUM:
        case TYPES_TY_ID:
        case TYPES_TY_NUMBER:
        case TYPES_TY_BOOL:
        case TYPES_TY_UNKNOWN:
            break;
        default:
            if (each->key.some)
                PUSH(&errors, type_error_new(TEXT("type-resource-for-key"),
                                             format("a key must be a string, number, or bool, not `{}`",
                                                    types_ty_text(&key)),
                                             key_span));
            else
                PUSH(&errors,
                     type_error_new(TEXT("type-resource-for-key"),
                                    format("`{}`'s elements are `{}`: add `key={}.<its id field>`, a string, "
                                           "number or bool no two elements share",
                                           r->name, types_ty_text(&key), each->item),
                                    key_span));
            break;
        }
    }
    return (struct types_scope_option_type_error_list_pair){{true, inner}, errors};
}

// each.rs:78-89
struct types_ty each_visible(const struct resource_decl *r, struct types_ty reply) {
    if (reply.kind == TYPES_TY_UNKNOWN)
        return reply;
    if (r->pages.some)
        return (struct types_ty){.kind = TYPES_TY_BOUNDED_LIST,
                                 .bounded_list = {BOX(reply), r->pages.value.max_pages}};
    if (r->each.some)
        return (struct types_ty){.kind = TYPES_TY_LIST, .list = BOX(reply)};
    return reply;
}

// each.rs:92-99
struct types_ty each_answer(const struct resource_decl *r, const struct types_ty *read) {
    if ((read->kind == TYPES_TY_LIST || read->kind == TYPES_TY_BOUNDED_LIST)
        && (r->each.some || r->pages.some))
        return types_ty_clone(read->kind == TYPES_TY_LIST ? read->list : read->bounded_list.item);
    return types_ty_clone(read);
}

// each.rs:102-113
bool each_gate(const struct resource_decl *r, const struct types_scope *scope,
               const struct types_shapes *shapes, struct type_error *error) {
    if (!r->gate.some)
        return true;
    struct types_ty t = {};
    if (!inference_infer(&r->gate.value, scope, shapes, &t, error))
        return false;
    if (t.kind == TYPES_TY_BOOL)
        return true;
    *error = type_error_dependent_if(
        type_error_new(TEXT("type-when-not-bool"),
                       format("`{}`'s `when` is a `bool`, given `{}`", r->name, types_ty_text(&t)),
                       expr_span(&r->gate.value)),
        t.kind == TYPES_TY_UNKNOWN);
    return false;
}
