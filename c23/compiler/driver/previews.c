// contract/cli/src/previews.rs
#include "driver.h"

static struct type_expr_option preview_named(struct slice name, struct syntax_span span) {
    return (struct type_expr_option){true, {TYPE_EXPR_NAMED, .named = {name, span}}};
}

// previews.rs:683-706
struct type_expr_option previews_ty_to_type_expr(const struct types_ty *ty, struct syntax_span span) {
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        return preview_named(TEXT("number"), span);
    case TYPES_TY_STRING:
        return preview_named(TEXT("string"), span);
    case TYPES_TY_BOOL:
        return preview_named(TEXT("bool"), span);
    case TYPES_TY_RECORD:
    case TYPES_TY_TAGGED_ENUM:
        return preview_named(ty->kind == TYPES_TY_RECORD ? ty->record : ty->tagged_enum, span);
    case TYPES_TY_LIST: {
        struct type_expr_option item = previews_ty_to_type_expr(ty->list, span);
        if (!item.some)
            return (struct type_expr_option){};
        return (struct type_expr_option){true, {TYPE_EXPR_LIST, .list = {BOX(item.value), span}}};
    }
    case TYPES_TY_BOUNDED_LIST: {
        struct type_expr_option item = previews_ty_to_type_expr(ty->bounded_list.item, span);
        if (!item.some || !ty->bounded_list.maximum)
            return (struct type_expr_option){};
        return (struct type_expr_option){
            true,
            {TYPE_EXPR_BOUNDED_LIST, .bounded_list = {BOX(item.value), ty->bounded_list.maximum, span}}};
    }
    case TYPES_TY_OPTION: {
        struct type_expr_option item = previews_ty_to_type_expr(ty->option, span);
        if (!item.some)
            return (struct type_expr_option){};
        return (struct type_expr_option){true, {TYPE_EXPR_OPTION, .option = {BOX(item.value), span}}};
    }
    case TYPES_TY_ENUM:
        return (struct type_expr_option){true,
                                         {TYPE_EXPR_ENUM, .enum_ = {slice_list_clone(ty->enum_), span}}};
    case TYPES_TY_ID:
        return (struct type_expr_option){true, {TYPE_EXPR_ID, .id = {ty->id.entity, ty->id.carrier, span}}};
    default:
        return (struct type_expr_option){};
    }
}
