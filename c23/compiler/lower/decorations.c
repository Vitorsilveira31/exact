// contract/lower/src/decorations.rs
#include "lower.h"

static const struct slice TEXT_TYPES_1[] = {TEXT("text"), TEXT("search"), TEXT("email"), TEXT("url"),
                                            TEXT("tel")};
static const struct slice_list TEXT_TYPES = {(void *)TEXT_TYPES_1, 5, 0};
static const struct slice DECORATIONS_PAINT_1[] = {
    TEXT("color"),       TEXT("background-color"), TEXT("text-decoration"), TEXT("text-decoration-line"),
    TEXT("text-shadow"),
};
const struct slice_list DECORATIONS_PAINT = {(void *)DECORATIONS_PAINT_1, 5, 0};

static const struct ast_attr *find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return attr;
    return nullptr;
}

// Whether every attribute called `name` is a literal text among `words`.
static bool only_literal_words(struct ast_attr_list attrs, struct slice name, struct slice_list words) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name)
            && !(attr->value.kind == EXPR_STR && slice_list_has(words, attr->value.str.text)))
            return false;
    return true;
}

// decorations.rs:11-40
bool decorations_check_field(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *out,
                             struct lower_error *error) {
    const struct ast_attr *decoration = find_attr(attrs, TEXT("decorations"));
    if (!decoration) {
        *out = (struct syntax_span_option){};
        return true;
    }
    bool plain = false;
    if (slice_is(tag, "textarea"))
        plain = only_literal_words(attrs, TEXT("markup"), LIST_OF(struct slice_list, TEXT("none")));
    else if (slice_is(tag, "input"))
        plain = only_literal_words(attrs, TEXT("type"), TEXT_TYPES);
    if (!plain)
        return error_err(
            TEXT("lower-decoration-field"),
            TEXT("`decorations` paints a plain `textarea` or an `input` whose `type` is `text`, `search`, "
                 "`email`, `url` or `tel`. A `markup=\"markdown\"` field's paint is its Markdown editor's"),
            decoration->span, error);
    const struct ast_attr *atoms = find_attr(attrs, TEXT("atoms"));
    if (atoms)
        return error_err(TEXT("lower-decoration-field"),
                         TEXT("A field draws either `atoms` or `decorations`. Remove one"), atoms->span,
                         error);
    *out = (struct syntax_span_option){true, decoration->span};
    return true;
}

// decorations.rs:43-105
bool lower_lowerer_declare_decorations(struct lower_lowerer *self, const struct ast_file *file,
                                       struct lower_error *error) {
    EACH (declaration, file->decorations) {
        struct json_list rows = {};
        EACH (attr, declaration->attrs) {
            if (!slice_list_has(DECORATIONS_PAINT, attr->name))
                return decorations_unsupported(attr, error);
            struct generated_style_id_expr_pair_list expanded = {};
            struct attr_target_option target = tags_attr(attr->name);
            if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
                EACH (id, target.value.styles)
                    PUSH(&expanded, {*id, expr_clone(&attr->value)});
            } else if (target.some && target.value.kind == ATTR_TARGET_SHORTHAND) {
                struct generated_style_id_list ids = shorthands_rows(attr->name);
                for (size_t index = 0; index < ids.count; index++) {
                    struct expr value = {};
                    if (!shorthands_component(&attr->value, attr->name, index, &value, error))
                        return false;
                    PUSH(&expanded, {ids.at[index], value});
                }
            } else {
                return decorations_unsupported(attr, error);
            }
            EACH (pair, expanded) {
                const struct expr *value = &pair->second;
                struct types_ty ty = {};
                if (value->kind == EXPR_NUMBER) {
                    ty.kind = TYPES_TY_NUMBER;
                } else if (value->kind == EXPR_STR) {
                    ty.kind = TYPES_TY_STRING;
                } else {
                    return error_err(
                        TEXT("lower-decoration-style"),
                        format("`decoration {}`'s `{}` takes a literal value", declaration->name, attr->name),
                        attr->span, error);
                }
                struct ast_attr component = *attr;
                component.value = expr_clone(value);
                struct types_scope scope = types_scope_default();
                if (!lower_lowerer_check_style(self, &component,
                                               LIST_OF(struct generated_style_id_list, pair->first), &ty,
                                               (struct font_use_list){}, &scope, error))
                    return false;
                struct json literal =
                    value->kind == EXPR_NUMBER ? json_f64(value->number.value) : json_text(value->str.text);
                PUSH(&rows, json_array(LIST_OF(struct json_list, json_u64((uint64_t)pair->first), literal)));
            }
        }
        bool duplicate = slice_json_map_has(self->decorations, declaration->name);
        slice_json_map_put(&self->decorations, declaration->name, json_array(rows));
        if (duplicate)
            return error_err(TEXT("lower-decoration-duplicate"),
                             format("`decoration {}` is declared twice", declaration->name),
                             declaration->span, error);
    }
    return true;
}

// decorations.rs:107-145
bool lower_lowerer_bind_decorations(struct lower_lowerer *self, const struct ast_attr *attr,
                                    const struct types_scope *scope, uint16_t locals,
                                    struct bindings_row_list *bindings, struct lower_error *error) {
    struct plan_code_types_ty_pair typed = {};
    if (!lower_lowerer_typed_code(self, &attr->value, scope, locals, &typed, error))
        return false;
    if (typed.second.kind != TYPES_TY_RECORD || !slice_is(typed.second.record, "TextDecorations"))
        return error_err(TEXT("lower-attr-type"), TEXT("`decorations` takes a `TextDecorations` record"),
                         attr->span, error);
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_DECORATIONS, typed.first, attr->written));
    struct slice_json_map table = {};
    const struct slice_slice_pair_list *aliases =
        u32_slice_slice_pair_list_map_get(self->decoration_scopes, attr->span.source_id);
    if (aliases) {
        EACH (alias, *aliases) {
            const struct json *rows = slice_json_map_get(self->decorations, alias->second);
            if (rows)
                slice_json_map_put(&table, alias->first, json_clone(*rows));
        }
    } else if (!self->decoration_scopes.count) {
        EACH (entry, self->decorations)
            slice_json_map_put(&table, entry->key, json_clone(entry->value));
    }
    struct json object = {.kind = JSON_OBJECT, .object = table};
    struct expr value = {.kind = EXPR_STR, .str = {json_print(object), attr->span}};
    struct plan_code_types_ty_pair styles = {};
    if (!lower_lowerer_typed_code(self, &value, scope, locals, &styles, error))
        return false;
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_DECORATION_STYLES, styles.first, false));
    return true;
}

// decorations.rs:159-168
bool decorations_unsupported(const struct ast_attr *attr, struct lower_error *error) {
    return error_err(
        TEXT("lower-decoration-style"),
        format("`{}` cannot style a decoration: a decoration paints and never moves text, so it takes what "
               "CSS's `::highlight()` admits: `color`, `background-color`, `text-decoration`, "
               "`text-decoration-line` or `text-shadow`",
               attr->name),
        attr->span, error);
}
