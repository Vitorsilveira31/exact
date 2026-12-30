// contract/lower/src/surface_signatures.rs
#include "lower.h"

// The fields of a shape, each one checked at the field position.
static struct slice_surface_type_pair_list surface_fields(const struct slice_types_ty_pair_list *fields,
                                                          const struct types_shapes *shapes) {
    struct slice_surface_type_pair_list out = {};
    for (uint32_t i = 0; i < fields->count; i++)
        PUSH(&out, {fields->at[i].first,
                    surface_type_checked(&fields->at[i].second, shapes, SURFACE_SIGNATURES_POSITION_FIELD)});
    return out;
}

// surface_signatures.rs:60-91
struct surface_type surface_type_checked(const struct types_ty *ty, const struct types_shapes *shapes,
                                         enum surface_signatures_position position) {
    bool in_argument = position == SURFACE_SIGNATURES_POSITION_ARGUMENT;
    bool in_field = position == SURFACE_SIGNATURES_POSITION_FIELD;
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        return (struct surface_type){SURFACE_TYPE_NUMBER};
    case TYPES_TY_ID:
        return (struct surface_type){ty->id.carrier == ID_CARRIER_NUMBER ? SURFACE_TYPE_NUMBER
                                                                         : SURFACE_TYPE_STRING};
    case TYPES_TY_STRING:
        return (struct surface_type){SURFACE_TYPE_STRING};
    case TYPES_TY_ENUM:
        return (struct surface_type){SURFACE_TYPE_ENUM, .enum_ = slice_list_clone(ty->enum_)};
    case TYPES_TY_TAGGED_ENUM: {
        if (in_field)
            return (struct surface_type){SURFACE_TYPE_NESTED_RECORD};
        struct slice_types_ty_pair_list_option fields =
            types_shapes_enum_record_fields(shapes, ty->tagged_enum);
        struct slice_surface_type_pair_list record = {};
        if (fields.some)
            record = surface_fields(&fields.value, shapes);
        return (struct surface_type){SURFACE_TYPE_RECORD, .record = record};
    }
    case TYPES_TY_BOOL:
        return (struct surface_type){SURFACE_TYPE_BOOL};
    case TYPES_TY_UNIT:
        return (struct surface_type){SURFACE_TYPE_UNIT};
    case TYPES_TY_OPTION:
        return (struct surface_type){SURFACE_TYPE_OPTION};
    case TYPES_TY_LIST:
        if (in_argument)
            return (struct surface_type){
                SURFACE_TYPE_LIST,
                .list = BOX(surface_type_checked(ty->list, shapes, SURFACE_SIGNATURES_POSITION_ITEM))};
        return (struct surface_type){SURFACE_TYPE_NESTED_LIST};
    case TYPES_TY_BOUNDED_LIST:
        if (in_argument)
            return (struct surface_type){SURFACE_TYPE_LIST,
                                         .list = BOX(surface_type_checked(ty->bounded_list.item, shapes,
                                                                          SURFACE_SIGNATURES_POSITION_ITEM))};
        return (struct surface_type){SURFACE_TYPE_NESTED_LIST};
    case TYPES_TY_RECORD: {
        if (in_field)
            return (struct surface_type){SURFACE_TYPE_NESTED_RECORD};
        const struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        if (!fields)
            UNREACHABLE("a record without a shape");
        return (struct surface_type){SURFACE_TYPE_RECORD, .record = surface_fields(fields, shapes)};
    }
    case TYPES_TY_ACTION:
        return (struct surface_type){SURFACE_TYPE_ACTION};
    case TYPES_TY_UNKNOWN:
        return (struct surface_type){SURFACE_TYPE_UNKNOWN};
    }
    UNREACHABLE("every type has a surface type");
}

// surface_signatures.rs:95-148
bool lower_lowerer_surface(struct lower_lowerer *self, const struct expr *value,
                           const struct types_scope *scope, uint16_t locals, struct syntax_span span,
                           struct u32_option instance, uint32_t *out, struct lower_error *error) {
    struct slice name;
    struct expr_list args = {};
    switch (value->kind) {
    case EXPR_IDENT:
        name = value->ident.name;
        break;
    case EXPR_CALL:
        name = value->call.name;
        args = value->call.args;
        break;
    default:
        *error =
            (struct lower_error){TEXT("lower-surface"), TEXT("a surface is a name or `name(args)`"), span};
        return false;
    }

    // The checked types, when the sites keep signatures and the instance has the call's arity.
    struct sites *sites = self->sites;
    bool keeps_signatures = sites && sites->surface_signatures.some;
    struct types_ty_list_option checked = {};
    if (keeps_signatures && instance.some) {
        struct types_ty_list_option arguments =
            component_types_surface_arguments(&self->types->components.at[0], instance.value, span);
        if (arguments.some && arguments.value.count == args.count)
            checked = arguments;
    }
    if (!checked.some && keeps_signatures && sites->needs_signatures) {
        *error = (struct lower_error){
            TEXT("lower-surface-signature"),
            format("Drawer {}: place the call on a canvas with a checked argument signature", name),
            span,
        };
        return false;
    }

    struct surface_type_list signature = {};
    if (checked.some)
        for (uint32_t i = 0; i < checked.value.count; i++)
            PUSH(&signature, surface_type_checked(&checked.value.at[i], &self->types->shapes,
                                                  SURFACE_SIGNATURES_POSITION_ARGUMENT));

    struct slice_plan_code_pair_list codes = {};
    for (uint32_t i = 0; i < args.count; i++) {
        struct slice arg_name = TEXT("");
        const struct expr *arg_value = &args.at[i];
        if (args.at[i].kind == EXPR_NAMED_ARG) {
            arg_name = args.at[i].named_arg.name;
            arg_value = args.at[i].named_arg.value;
        }
        struct plan_code code;
        if (!lower_lowerer_expr_code(self, arg_value, scope, locals, &code, error))
            return false;
        PUSH(&codes, {arg_name, code});
    }
    uint32_t id = plan_builder_surface(&self->b, name, codes);
    if (checked.some)
        u32_surface_type_list_map_put(&self->sites->surface_signatures.value, id, signature);
    *out = id;
    return true;
}
