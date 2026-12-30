// contract/types/src/native_view.rs
#include "types.h"

// native_view.rs:6-8
bool native_view_fits(struct slice decl, const struct types_ty *ty) {
    return native_view_agrees(decl, ty, FLOW_GIVEN);
}

// native_view.rs:11-13
bool native_view_receives(const struct types_ty *ty, struct slice decl) {
    return ty->kind != TYPES_TY_UNKNOWN && native_view_agrees(decl, ty, FLOW_RECEIVED);
}

// native_view.rs:25-39
bool native_view_check_handler(struct types_ty_list params, struct slice_list args, bool local,
                               struct mismatch *error) {
    if (params.count > args.count || (local && params.count < args.count)) {
        *error = (struct mismatch){.kind = MISMATCH_ARITY};
        return false;
    }
    for (uint32_t i = 0; i < params.count; i++) {
        if (!native_view_receives(&params.at[i], args.at[i])) {
            *error = (struct mismatch){.kind = MISMATCH_ARGUMENT,
                                       .argument = {.type = &params.at[i], .name = args.at[i]}};
            return false;
        }
    }
    return true;
}

// native_view.rs:51-54
struct slice_list_option native_view_cases(struct slice decl) {
    struct slice cases = {};
    if (!slice_strip_prefix(decl, TEXT("enum<"), &cases) || !slice_strip_suffix(cases, TEXT(">"), &cases))
        return (struct slice_list_option){};
    struct slice_list out = {};
    struct slice_list parts = slice_split(cases, TEXT("|"));
    EACH (part, parts)
        PUSH(&out, slice_trim(*part));
    return (struct slice_list_option){true, out};
}

// native_view.rs:56-59
struct slice_option native_view_id_entity(struct slice decl) {
    struct slice entity = {};
    if (!slice_strip_prefix(decl, TEXT("Id<"), &entity) || !slice_strip_suffix(entity, TEXT(">"), &entity))
        return (struct slice_option){};
    return (struct slice_option){true, entity};
}

// native_view.rs:61-99
bool native_view_agrees(struct slice decl, const struct types_ty *ty, enum flow flow) {
    decl = slice_trim(decl);
    if (ty->kind == TYPES_TY_UNKNOWN || slice_starts(decl, TEXT("handle<")))
        return true;
    struct slice inner = {};
    if (slice_strip_prefix(decl, TEXT("option<"), &inner) && slice_strip_suffix(inner, TEXT(">"), &inner)) {
        const struct types_ty *t = ty->kind == TYPES_TY_OPTION ? ty->option : ty;
        return native_view_agrees(inner, t, flow);
    }
    bool list =
        slice_strip_suffix(decl, TEXT("[]"), &inner)
        || (slice_strip_prefix(decl, TEXT("list<"), &inner) && slice_strip_suffix(inner, TEXT(">"), &inner));
    if (list) {
        if (ty->kind == TYPES_TY_LIST)
            return native_view_agrees(inner, ty->list, flow);
        if (ty->kind == TYPES_TY_BOUNDED_LIST)
            return native_view_agrees(inner, ty->bounded_list.item, flow);
        return false;
    }
    switch (ty->kind) {
    case TYPES_TY_ID: {
        if (ty->id.carrier != ID_CARRIER_STRING)
            return false;
        struct slice_option entity = native_view_id_entity(decl);
        return entity.some && slice_equal(entity.value, ty->id.entity);
    }
    case TYPES_TY_STRING:
        return slice_is(decl, "string");
    case TYPES_TY_ENUM: {
        // Every case the value can take is one the receiving side names.
        if (flow == FLOW_GIVEN) {
            if (slice_is(decl, "string"))
                return true;
            struct slice_list_option cases = native_view_cases(decl);
            if (!cases.some)
                return false;
            for (uint32_t i = 0; i < ty->enum_.count; i++) {
                if (!slice_list_has(cases.value, ty->enum_.at[i]))
                    return false;
            }
            return true;
        }
        struct slice_list_option cases = native_view_cases(decl);
        if (!cases.some)
            return false;
        for (uint32_t i = 0; i < cases.value.count; i++) {
            if (!slice_list_has(ty->enum_, cases.value.at[i]))
                return false;
        }
        return true;
    }
    case TYPES_TY_NUMBER:
        return slice_is(decl, "number");
    case TYPES_TY_BOOL:
        return slice_is(decl, "bool");
    case TYPES_TY_RECORD:
        return slice_equal(decl, ty->record);
    default:
        return false;
    }
}
