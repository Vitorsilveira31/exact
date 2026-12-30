// contract/lower/src/type_tokens.rs
#include "lower.h"

// A token a value names: its name as written, its values and where it is written.
struct type_tokens_named {
    struct slice name;
    struct slice_list values;
    struct syntax_span span;
};
LIST(type_tokens_named_list, struct type_tokens_named);

// A family stack the theme has given a number.
struct type_tokens_stack {
    struct slice family;
    uint16_t id;
};
LIST(type_tokens_stack_list, struct type_tokens_stack);

// A font a type token's family names: its name in messages and its declaration.
struct type_tokens_shipped {
    struct slice member;
    const struct declared_font *font;
};
LIST(type_tokens_shipped_list, struct type_tokens_shipped);

static bool type_tokens_bundled_faces(struct slice name, struct slice value, struct font_use_list font,
                                      struct slice_declared_font_map declared, struct syntax_span span,
                                      struct lower_error *error);

// `n as u16` for a stack id: a float saturates to the range of the type.
static uint16_t type_tokens_u16(double n) {
    if (!(n > 0))
        return 0;
    if (n >= UINT16_MAX)
        return UINT16_MAX;
    return (uint16_t)n;
}

// The stack a family was given, for `typeface_entry`.
static struct u16_option type_tokens_stack_id(void *context, struct slice family) {
    struct type_tokens_stack_list *stacks = context;
    EACH (s, *stacks)
        if (slice_equal(s->family, family))
            return (struct u16_option){true, s->id};
    return (struct u16_option){};
}

// type_tokens.rs:12-29
struct generated_style_id_list_option type_tokens_longhands(struct slice value) {
    struct type_parts_option parsed = typeface_parts(value);
    if (!parsed.some)
        return (struct generated_style_id_list_option){};
    struct type_parts p = parsed.value;
    struct generated_style_id_list out = {};
    if (p.style.some)
        PUSH(&out, GENERATED_STYLE_ID_FONT_STYLE);
    if (p.weight.some)
        PUSH(&out, GENERATED_STYLE_ID_FONT_WEIGHT);
    PUSH(&out, GENERATED_STYLE_ID_FONT_SIZE);
    if (p.leading.some)
        PUSH(&out, GENERATED_STYLE_ID_LINE_HEIGHT);
    if (p.family.some)
        PUSH(&out, GENERATED_STYLE_ID_FONT_FAMILY);
    return (struct generated_style_id_list_option){true, out};
}

// type_tokens.rs:35-86
struct slice_list lower_lowerer_theme_stacks(struct lower_lowerer *self) {
    struct type_tokens_stack_list stacks = {};
    struct slice_list out = {};
    EACH (e, self->theme) {
        struct slice_list values = {};
        PUSH(&values, e->value);
        EACH (slice, e->slices)
            PUSH(&values, *slice);
        enum theme_kind kernel;
        if (e->kind == MEASURE_KIND_TYPE) {
            kernel = THEME_KIND_TYPE;
        } else if (e->kind == MEASURE_KIND_FAMILY) {
            kernel = THEME_KIND_FAMILY;
        } else {
            PUSH(&out, values.at[0]);
            continue;
        }
        EACH (value, values) {
            struct slice_option family = {};
            if (e->kind == MEASURE_KIND_FAMILY) {
                family = (struct slice_option){true, slice_trim(*value)};
            } else {
                struct type_parts_option parts = typeface_parts(*value);
                if (parts.some)
                    family = parts.value.family;
            }
            if (!family.some)
                continue;
            bool known = false;
            EACH (s, stacks)
                known |= slice_equal(s->family, family.value);
            if (known)
                continue;
            struct expr stack = {.kind = EXPR_STR, .str = {.text = family.value, .span = e->span}};
            struct lower_error error = {};
            if (lower_lowerer_replace_family(self, &stack, &error)) {
                if (stack.kind == EXPR_NUMBER) {
                    struct type_tokens_stack found = {family.value, type_tokens_u16(stack.number.value)};
                    PUSH(&stacks, found);
                }
            } else {
                lower_lowerer_own_push(self, error);
            }
        }
        struct slice_option entry = typeface_entry(kernel, values.at[0], type_tokens_stack_id, &stacks);
        PUSH(&out, entry.some ? entry.value : values.at[0]);
    }
    return out;
}

// type_tokens.rs:92-122
bool lower_lowerer_type_font(struct lower_lowerer *self, const struct ast_attr *a,
                             const struct types_scope *scope, uint16_t locals, struct font_use_list font,
                             struct bindings_row_list *bindings, bool *out, struct lower_error *error) {
    struct generated_style_id_list_option rows = {};
    if (!type_tokens_tokens_named(&self->cx, a, MEASURE_KIND_TYPE, font, self->declared_fonts,
                                  self->element_children, &rows, error))
        return false;
    if (!rows.some) {
        *out = false;
        return true;
    }
    struct plan_code_types_ty_pair typed = {};
    if (!lower_lowerer_typed_code(self, &a->value, scope, locals, &typed, error))
        return false;
    EACH (row, rows.value)
        PUSH(bindings, lower_style_row(*row, typed.first, a->written));
    struct plan_value marked = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
    PUSH(bindings,
         lower_prop_row(GENERATED_PROP_ID_FONT_SHORTHAND, plan_builder_constant(&self->b, &marked), IMPLIED));
    *out = true;
    return true;
}

// type_tokens.rs:126-148
bool lower_lowerer_family_token(struct lower_lowerer *self, const struct ast_attr *a,
                                const struct types_scope *scope, uint16_t locals,
                                struct bindings_row_list *bindings, bool *out, struct lower_error *error) {
    struct generated_style_id_list_option rows = {};
    if (!type_tokens_tokens_named(&self->cx, a, MEASURE_KIND_FAMILY, (struct font_use_list){},
                                  self->declared_fonts, self->element_children, &rows, error))
        return false;
    if (!rows.some) {
        *out = false;
        return true;
    }
    struct plan_code_types_ty_pair typed = {};
    if (!lower_lowerer_typed_code(self, &a->value, scope, locals, &typed, error))
        return false;
    PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_FONT_FAMILY, typed.first, a->written));
    *out = true;
    return true;
}

// type_tokens.rs:155-210
// A type token's written style and weight, where its family, or the node's `font-family` when it
// names none (`font`), is a font the app ships (`declared`): a face of it, as `font-weight` and
// `font-style` beside `font-family` are checked (v1 never synthesizes one).
static bool type_tokens_bundled_faces(struct slice name, struct slice value, struct font_use_list font,
                                      struct slice_declared_font_map declared, struct syntax_span span,
                                      struct lower_error *error) {
    struct type_parts_option parsed = typeface_parts(value);
    if (!parsed.some)
        return true;
    struct type_parts p = parsed.value;
    // The token's style, else the node's `font-style` where it is known
    // (a style neither says is not checked).
    struct bool_option italic = {};
    if (p.style.some) {
        italic = (struct bool_option){true, slice_is(p.style.value, "italic")};
    } else {
        EACH (u, font)
            if (u->italic.some) {
                italic = u->italic;
                break;
            }
    }
    uint16_t weight = 400;
    uint16_t written_weight;
    if (p.weight.some && slice_u16(p.weight.value, &written_weight))
        weight = written_weight;
    struct type_tokens_shipped_list shipped = {};
    if (p.family.some) {
        struct bool_slice_pair_list members = typeface_family_members(p.family.value);
        EACH (member, members) {
            if (!member->first)
                continue;
            EACH (d, declared)
                if (slice_equal_ignore_case(d->key, member->second)) {
                    PUSH(&shipped, {format("`{}`", d->key), &d->value});
                    break;
                }
        }
    } else if (p.style.some || p.weight.some) {
        // Only what the token writes: an unwritten style or weight is the node's, checked where it is written.
        EACH (u, font)
            PUSH(&shipped, {TEXT("its `font-family`"), &u->font});
    }
    EACH (s, shipped) {
        bool face = false;
        EACH (f, s->font->faces)
            face |= (!italic.some || f->second == italic.value) && (weight < 600 || f->first >= 600);
        if (!face) {
            const char *style = !italic.some ? "" : italic.value ? "italic" : "normal";
            return error_err(TEXT("lower-font-face"),
                             format("`{}` is `{}`: {} has no real {}{} face; v1 never synthesizes one", name,
                                    value, s->member, weight >= 600 ? "bold " : "", style),
                             span, error);
        }
    }
    return true;
}

// type_tokens.rs:219-321
bool type_tokens_tokens_named(struct lower_cx *cx, const struct ast_attr *a, enum measure_kind kind,
                              struct font_use_list font, struct slice_declared_font_map declared,
                              bool element_children, struct generated_style_id_list_option *out,
                              struct lower_error *error) {
    struct slice_expr_ref_pair_list bound = {};
    struct expr_ref_list leaves = {};
    theme_leaves(&a->value, &bound, &leaves);
    struct type_tokens_named_list named = {};
    EACH (leaf, leaves) {
        const struct expr *e = *leaf;
        if (e->kind != EXPR_STR)
            continue;
        struct measure_kind_slice_list_pair_option measured = theme_measure_values(cx, e->str.text);
        if (measured.some && measured.value.first == kind) {
            struct type_tokens_named token = {slice_trim(e->str.text), measured.value.second, e->str.span};
            PUSH(&named, token);
        }
    }
    // A token of the other kind, undotted (`heading`), is no family's
    // name or text style here: refused, naming the row that names it.
    EACH (leaf, leaves) {
        const struct expr *e = *leaf;
        if (e->kind != EXPR_STR)
            continue;
        struct measure_kind_slice_list_pair_option other = theme_measure_values(cx, e->str.text);
        if (!other.some
            || (other.value.first != MEASURE_KIND_TYPE && other.value.first != MEASURE_KIND_FAMILY))
            continue;
        if (other.value.first != kind) {
            const char *row = other.value.first == MEASURE_KIND_TYPE ? "font" : "font-family";
            return error_err(TEXT("forma-kind"),
                             format("`{}=\"{}\"`: `{}` is a {} token, which `{}` names", a->name,
                                    slice_trim(e->str.text), slice_trim(e->str.text),
                                    measure_kind_name(other.value.first), row),
                             e->str.span, error);
        }
    }
    if (!named.count) {
        *out = (struct generated_style_id_list_option){};
        return true;
    }
    const char *what = kind == MEASURE_KIND_TYPE ? "type" : "family";
    if (named.count != leaves.count)
        return error_err(
            TEXT("forma-kind"),
            format(
                "`{}` names a {} token in one arm and something else in another: each arm names a {} token",
                a->name, what, what),
            expr_span(&a->value), error);
    struct generated_style_id_list_option rows = {};
    EACH (entry, named) {
        if (kind != MEASURE_KIND_TYPE)
            continue;
        EACH (value, entry->values) {
            struct generated_style_id_list_option written = type_tokens_longhands(*value);
            if (!written.some)
                return error_err(TEXT("forma-kind"),
                                 format("`{}` is `{}`, which no `font` longhand reads as a type value",
                                        entry->name, *value),
                                 entry->span, error);
            if (!type_tokens_bundled_faces(entry->name, *value, font, declared, entry->span, error))
                return false;
            if (rows.some && !generated_style_id_list_option_equal(written, rows))
                return error_err(
                    TEXT("forma-type-longhands"),
                    format("`{}` writes other longhands than another value `{}` may be (`{}`): a type "
                           "token's tuples, and the tokens one row chooses between, write the same "
                           "longhands, since which rows a token writes is lowered",
                           entry->name, a->name, *value),
                    entry->span, error);
            rows = written;
        }
    }
    bool varies = false;
    EACH (entry, named)
        varies |= entry->values.count > 1;
    if (varies && element_children) {
        EACH (entry, named)
            if (entry->values.count > 1)
                return error_err(
                    TEXT("forma-inherited-axis"),
                    format("`{}=\"{}\"`: `{}` varies by an app axis, and its rows are inherited by this "
                           "node's children, which a mode boundary would not choose again: write it on the "
                           "text, not its container (a pin would not reach inherited type)",
                           a->name, entry->name, entry->name),
                    expr_span(&a->value), error);
    }
    *out = (struct generated_style_id_list_option){true, rows.value};
    return true;
}
