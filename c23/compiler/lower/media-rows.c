// contract/lower/src/media_rows.rs
#include "lower.h"

static bool has_style_id(struct generated_style_id_list ids, enum generated_style_id id) {
    EACH (x, ids)
        if (*x == id)
            return true;
    return false;
}

static bool has_row_named(struct ast_attr_list rows, struct slice name) {
    EACH (a, rows)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static bool rows_have_unset(struct ast_attr_list rows) {
    EACH (row, rows)
        if (media_unset(&row->value))
            return true;
    return false;
}

// A row another row's name overrides, and a style row that no optional row keeps.
static bool row_dropped(struct ast_attr_list attrs, struct slice_list optional, uint32_t i) {
    return media_rows_overridden(attrs, i) && tags_style(attrs.at[i].name)
           && !slice_list_has(optional, attrs.at[i].name);
}

// Whether `a` is another row's longhand that `row` shares a style row with.
static bool is_longhand_of(const struct ast_attr *a, const struct ast_attr *row,
                           struct generated_style_id_list ids) {
    if (slice_equal(a->name, row->name) || state_of(a->name).some)
        return false;
    EACH (id, anatomy_rows_of(a))
        if (has_style_id(ids, *id))
            return true;
    return false;
}

// media_rows.rs:13-57
bool media_rows_declarations(struct ast_attr_list attrs, const struct types_scope *scope,
                             const struct types_shapes *shapes,
                             const struct expr *(*body)(void *context, struct slice), void *context,
                             struct ast_attr_list_option_slice_list_pair *out, struct lower_error *error) {
    struct ast_attr_list_option prepared = {};
    struct slice_list optional = {};
    for (uint32_t i = 0; i < attrs.count; i++) {
        const struct ast_attr *attr = &attrs.at[i];
        bool literal =
            attr->value.kind == EXPR_STR || attr->value.kind == EXPR_NUMBER || attr->value.kind == EXPR_BOOL;
        if (literal || !tags_style(attr->name) || media_rows_overridden(attrs, i))
            continue;
        struct types_ty ty = {};
        struct type_error infer_error = {};
        if (!inference_infer(&attr->value, scope, shapes, &ty, &infer_error) || ty.kind != TYPES_TY_OPTION)
            continue;
        const struct types_ty *inner = ty.option;
        if (inner->kind != TYPES_TY_NUMBER && inner->kind != TYPES_TY_STRING && inner->kind != TYPES_TY_ENUM
            && inner->kind != TYPES_TY_UNKNOWN)
            continue;
        struct attr_target_option target = tags_attr(attr->name);
        if (target.some && style_syntax(&target.value) == STYLE_SYNTAX_SIDES)
            TRY(shorthands_computed_list(attr->name, &attr->value, body, context, error));
        if (inner->kind == TYPES_TY_NUMBER
            && has_style_id(anatomy_rows_of(attr), GENERATED_STYLE_ID_BOX_SHADOW)) {
            *error = values_shadow_text(attr, attr->span);
            return false;
        }
        PUSH(&optional, attr->name);
        if (!prepared.some)
            prepared = (struct ast_attr_list_option){true, ast_attr_list_clone(attrs)};
        prepared.value.at[i].value = media_rows_payload(attr->value);
    }
    bool any_dropped = false;
    for (uint32_t i = 0; i < attrs.count && !any_dropped; i++)
        any_dropped = row_dropped(attrs, optional, i);
    if (any_dropped) {
        if (!prepared.some)
            prepared = (struct ast_attr_list_option){true, ast_attr_list_clone(attrs)};
        struct ast_attr_list *rows = &prepared.value;
        uint32_t kept = 0;
        for (uint32_t i = 0; i < attrs.count; i++)
            if (!row_dropped(attrs, optional, i))
                rows->at[kept++] = rows->at[i];
        rows->count = kept;
    }
    *out = (struct ast_attr_list_option_slice_list_pair){prepared, optional};
    return true;
}

// media_rows.rs:60-62
bool media_rows_overridden(struct ast_attr_list rows, size_t i) {
    for (size_t j = i + 1; j < rows.count; j++)
        if (slice_equal(rows.at[j].name, rows.at[i].name))
            return true;
    return false;
}

// media_rows.rs:66-104
struct expr media_rows_payload(struct expr value) {
    struct syntax_span span = expr_span(&value);
    switch (value.kind) {
    case EXPR_NONE:
        return value;
    case EXPR_SOME:
        if (!expr_in_optional_chain(value.some.value))
            return *value.some.value;
        break;
    case EXPR_TYPED:
        return media_rows_payload(*value.typed.value);
    case EXPR_LET:
        return (struct expr){EXPR_LET, .let = {value.let.name, value.let.value,
                                               BOX(media_rows_payload(*value.let.body)), span}};
    case EXPR_TERNARY:
        return (struct expr){EXPR_TERNARY,
                             .ternary = {value.ternary.condition, BOX(media_rows_payload(*value.ternary.yes)),
                                         BOX(media_rows_payload(*value.ternary.no)), span}};
    case EXPR_MATCH:
        return (struct expr){EXPR_MATCH, .match = {value.match.subject, value.match.var,
                                                   BOX(media_rows_payload(*value.match.some)),
                                                   BOX(media_rows_payload(*value.match.none)), span}};
    default:
        break;
    }
    return (struct expr){EXPR_MATCH,
                         .match = {BOX(value), TEXT("$style"),
                                   BOX((struct expr){EXPR_IDENT, .ident = {TEXT("$style"), span}}),
                                   BOX((struct expr){EXPR_NONE, .none = span}), span}};
}

// media_rows.rs:108-138
struct ast_attr_list_option media_rows_fill(
    struct ast_attr_list_option *class, struct ast_attr_list own,
    struct generated_style_id_expr_pair_list (*unwritten)(void *context), void *context,
    struct slice_list optional) {
    bool unset_row = rows_have_unset(own) || (class->some && rows_have_unset(class->value));
    if (!optional.count && !unset_row)
        return (struct ast_attr_list_option){};
    struct generated_style_id_expr_pair_list unwritten_rows = unwritten(context);
    struct ast_attr_list_option sheet = TAKE(class);
    struct ast_attr_list rows = {};
    EACH (row, sheet.value)
        media_rows_push(&rows, row, unwritten_rows, false);
    size_t start = rows.count;
    for (size_t i = 0; i < own.count; i++) {
        const struct ast_attr *row = &own.at[i];
        // The filled row holds the earlier row's value, so the earlier row goes.
        bool has_under = false;
        size_t under = 0;
        for (size_t j = 0; j < rows.count && !has_under; j++)
            if (slice_equal(rows.at[j].name, row->name)) {
                has_under = true;
                under = j;
            }
        bool is_optional = slice_list_has(optional, row->name) && !media_rows_overridden(own, i);
        media_rows_push(&rows, row, unwritten_rows, is_optional);
        if (has_under) {
            REMOVE(&rows, under, 1);
            start -= under < start;
        }
    }
    struct ast_attr_list own_rows = COPY(SUBLIST(rows, start, rows.count));
    rows.count = start;
    *class = sheet.some ? (struct ast_attr_list_option){true, rows} : (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, own_rows};
}

// media_rows.rs:140-168
void media_rows_push(struct ast_attr_list *rows, const struct ast_attr *row,
                     struct generated_style_id_expr_pair_list unwritten, bool optional) {
    if (!optional && !media_unset(&row->value)) {
        PUSH(rows, ast_attr_clone(row));
        return;
    }
    struct generated_style_id_list ids = anatomy_rows_of(row);
    bool same = has_row_named(*rows, row->name);
    bool any_longhand = false;
    EACH (a, *rows)
        if (is_longhand_of(a, row, ids)) {
            any_longhand = true;
            break;
        }
    bool split = ids.count > 1 && !state_of(row->name).some && (!same || any_longhand);
    struct ast_attr_list parts = {};
    struct ast_attr_list_option longhands = {};
    if (split)
        longhands = class_longhands(row, optional);
    if (longhands.some)
        parts = longhands.value;
    else
        PUSH(&parts, ast_attr_clone(row));
    EACH (p, parts) {
        struct ast_attr part = ast_attr_clone(p);
        struct expr_option under = media_rows_under(*rows, &part, unwritten);
        if (under.some) {
            if (optional)
                part.value = states_over(part.value, &under.value);
            else
                media_over(&part.value, &under.value);
            part.written = part.written && !states_metric_in(&part.value);
        }
        PUSH(rows, part);
    }
}

// media_rows.rs:171-187
struct expr_option media_rows_under(struct ast_attr_list rows, const struct ast_attr *row,
                                    struct generated_style_id_expr_pair_list unwritten) {
    struct generated_style_id_list ids = anatomy_rows_of(row);
    bool single = ids.count == 1 && !state_of(row->name).some;
    EACH_BACK (a, rows) {
        if (slice_equal(a->name, row->name))
            return (struct expr_option){true, expr_clone(&a->value)};
        if (single && !state_of(a->name).some && has_style_id(anatomy_rows_of(a), ids.at[0])) {
            struct ast_attr_list_option parts = class_longhands(a, true);
            if (!parts.some)
                return (struct expr_option){};
            EACH (p, parts.value) {
                if (generated_style_id_list_equal(anatomy_rows_of(p), ids))
                    return (struct expr_option){true, expr_clone(&p->value)};
            }
            return (struct expr_option){};
        }
    }
    EACH_BACK (pair, unwritten) {
        if (single && pair->first == ids.at[0])
            return (struct expr_option){true, expr_clone(&pair->second)};
    }
    return (struct expr_option){};
}
