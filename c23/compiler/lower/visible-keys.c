// contract/lower/src/visible_keys.rs
#include "lower.h"

// visible_keys.rs:18-24
struct slice_option visible_keys_kind(const struct types_ty *key) {
    if (key->kind == TYPES_TY_STRING || key->kind == TYPES_TY_ENUM
        || (key->kind == TYPES_TY_ID && key->id.carrier == ID_CARRIER_STRING))
        return (struct slice_option){true, TEXT("string")};
    if (key->kind == TYPES_TY_NUMBER || (key->kind == TYPES_TY_ID && key->id.carrier == ID_CARRIER_NUMBER))
        return (struct slice_option){true, TEXT("number")};
    return (struct slice_option){};
}

// visible_keys.rs:27-36
struct slice_types_ty_pair_list lower_lowerer_fields(struct lower_lowerer *self, const struct types_ty *ty) {
    const struct types_ty *record = ty;
    if (ty->kind == TYPES_TY_OPTION)
        record = ty->option;
    if (record->kind != TYPES_TY_RECORD)
        return (struct slice_types_ty_pair_list){};
    struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, record->record);
    return fields ? *fields : (struct slice_types_ty_pair_list){};
}

// visible_keys.rs:38-74
bool lower_lowerer_read_visible_keys(struct lower_lowerer *self, const struct resource_decl *r,
                                     const struct types_ty *ty, struct lower_error *error) {
    if (!slice_equal(r->source, TEXT("exactGeometry")))
        return true;
    struct slice_types_ty_pair_list fields = lower_lowerer_fields(self, ty);
    struct slice_types_ty_pair *scroll = nullptr;
    EACH (field, fields)
        if (slice_equal(field->first, TEXT("scroll"))) {
            scroll = field;
            break;
        }
    struct slice_types_ty_pair_list scroll_fields = {};
    if (scroll)
        scroll_fields = lower_lowerer_fields(self, &scroll->second);
    struct slice_types_ty_pair *keys = nullptr;
    EACH (field, scroll_fields)
        if (slice_equal(field->first, TEXT("visibleKeys"))) {
            keys = field;
            break;
        }
    if (!keys) {
        if (r->args.count > 1)
            return error_err(
                TEXT("lower-visible-keys"),
                TEXT("`threshold` says how much of a row has to show before `scroll.visibleKeys` holds "
                     "its key, and this shape does not read those keys. Remove `threshold`, or read them: "
                     "`type Port = { visibleKeys: string[] }` and `scroll: Port?` in the shape"),
                expr_span(&r->args.at[1]), error);
        return true;
    }
    struct slice kind = {};
    const struct types_ty *keys_ty = &keys->second;
    if (keys_ty->kind == TYPES_TY_LIST && keys_ty->list->kind == TYPES_TY_STRING) {
        kind = TEXT("string");
    } else if (keys_ty->kind == TYPES_TY_LIST && keys_ty->list->kind == TYPES_TY_NUMBER) {
        kind = TEXT("number");
    } else {
        return error_err(
            TEXT("lower-visible-keys"),
            format("`visibleKeys` is a list of row keys: declare it `string[]`, or `number[]` for a "
                   "`for` that is keyed by a number, not `{}`",
                   types_ty_text(keys_ty)),
            r->span, error);
    }
    EACH (field, scroll_fields)
        if (!slice_equal(field->first, TEXT("visibleKeys")))
            return error_err(
                TEXT("lower-visible-keys"),
                format("read `visibleKeys` and `{}` with two resources, each with its own shape. The rows "
                       "that show and the insets of a scroller become known at different times",
                       field->first),
                r->span, error);
    if (!r->args.count || r->args.at[0].kind != EXPR_STR)
        return true;
    const struct expr *first = &r->args.at[0];
    struct slice target = first->str.text;
    struct syntax_span span = first->str.span;
    if (!collection_has_virtual_list(self->reveal_view, target, false))
        return error_err(
            TEXT("lower-visible-keys"),
            format("`visibleKeys` reads the rows of a virtualized list, and no `list virtualized=true` "
                   "here has `id={:?}`. For another element, use `intersect` on it",
                   target),
            span, error);
    PUSH(&self->visible_readers, ((struct visible_keys_reader){target, kind, r->span}));
    return true;
}

// Whether the `visibleKeys` resource `r` reads the list that the `for` `id` names.
static bool visible_keys_reads(const struct expr *id, const struct visible_keys_reader *r) {
    struct bool_option matches = place_matches_id(id, r->target);
    return matches.some && matches.value;
}

// visible_keys.rs:77-102
bool lower_lowerer_check_visible_keys(struct lower_lowerer *self, const struct expr *id,
                                      struct ast_node_list children, const struct types_scope *scope,
                                      struct lower_error *error) {
    bool any = false;
    EACH (r, self->visible_readers)
        if (visible_keys_reads(id, r)) {
            any = true;
            break;
        }
    if (!any)
        return true;
    struct types_ty_option key = lower_lowerer_row_key(self, children, scope);
    if (!key.some)
        return true;
    struct slice_option keyed = visible_keys_kind(&key.value);
    EACH (r, self->visible_readers) {
        if (!visible_keys_reads(id, r))
            continue;
        if (keyed.some && slice_equal(keyed.value, r->kind))
            continue;
        struct slice remedy = TEXT("Key the `for` by a string or a number");
        if (keyed.some)
            remedy = format("Declare `visibleKeys: {}[]`", keyed.value);
        return error_err(
            TEXT("lower-visible-keys"),
            format("`visibleKeys` is declared `{}[]`, and the `for` of the list {:?} is keyed by a {}. {}",
                   r->kind, r->target, types_ty_text(&key.value), remedy),
            r->span, error);
    }
    return true;
}
