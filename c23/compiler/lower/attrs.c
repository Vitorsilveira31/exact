// contract/lower/src/attrs.rs
#include "lower.h"

static bool attrs_is_string_list(const struct types_ty *ty);
static bool lower_lowerer_encode_list(struct lower_lowerer *self, struct asm_ *asm_, struct syntax_span span,
                                      uint16_t *depth, struct lower_error *error);

// attrs.rs:14-29
bool attrs_compile_positional_prop(struct lower_lowerer *l, struct slice tag, const struct expr *expr,
                                   enum generated_prop_id prop, const struct types_scope *scope,
                                   uint16_t locals, struct plan_code *out, struct lower_error *error) {
    struct asm_ asm_ = asm__new();
    uint16_t depth = locals;
    struct types_ty ty;
    TRY(expr_compile(l, &asm_, expr, scope, &depth, &ty, error));
    TRY(prop_value_check_prop_value(&l->cx, tag, expr, expr_span(expr), prop, &ty, error));
    if (prop == GENERATED_PROP_ID_TEXT && ty.kind == TYPES_TY_NUMBER)
        asm__call(&asm_, STDLIB_TO_STRING);
    *out = plan_builder_code(&l->b, asm_);
    return true;
}

// One length of an inset or a radius: `0`, `<n>px`, or `@` for the next value of the template.
static struct expr_option lift_pixels(struct slice word, struct expr_ref_list values, uint32_t *next,
                                      struct syntax_span span) {
    struct slice raw = word;
    if (!slice_is(word, "0") && !slice_strip_suffix(word, TEXT("px"), &raw))
        return (struct expr_option){};
    if (slice_is(raw, "@")) {
        if (*next == values.count)
            return (struct expr_option){};
        return (struct expr_option){true, expr_clone(values.at[(*next)++])};
    }
    float n;
    if (!slice_f32(raw, &n) || !isfinite(n))
        return (struct expr_option){};
    return (struct expr_option){true, {.kind = EXPR_NUMBER, .number = {.value = n, .span = span}}};
}

// attrs.rs:33-78
struct expr_expr_pair_option attrs_lift_geometry(const struct ast_attr *a) {
    struct expr_ref_list values = {};
    struct builder shape = {};
    switch (a->value.kind) {
    case EXPR_STR:
        if (slice_contains(a->value.str.text, TEXT("@")))
            return (struct expr_expr_pair_option){};
        put(&shape, a->value.str.text);
        break;
    case EXPR_TEMPLATE:
        EACH (part, a->value.template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT && !slice_contains(part->text, TEXT("@"))) {
                put(&shape, part->text);
            } else if (part->kind == TEMPLATE_PART_EXPR) {
                put_byte(&shape, '@');
                PUSH(&values, &part->expr);
            } else {
                return (struct expr_expr_pair_option){};
            }
        }
        break;
    default:
        return (struct expr_expr_pair_option){};
    }
    struct slice inner, body;
    if (!slice_strip_prefix(slice_trim(built(&shape)), TEXT("inset("), &inner)
        || !slice_strip_suffix(inner, TEXT(")"), &body))
        return (struct expr_expr_pair_option){};
    struct slice_list words = slice_split_ascii_whitespace(body);
    uint32_t word = 0, next = 0;
    if (word == words.count)
        return (struct expr_expr_pair_option){};
    struct expr_option inset = lift_pixels(words.at[word++], values, &next, a->span);
    if (!inset.some)
        return (struct expr_expr_pair_option){};
    struct expr radius = {.kind = EXPR_NUMBER, .number = {.value = 0., .span = a->span}};
    if (word < words.count) {
        if (!slice_is(words.at[word++], "round") || word == words.count)
            return (struct expr_expr_pair_option){};
        struct expr_option round = lift_pixels(words.at[word++], values, &next, a->span);
        if (!round.some)
            return (struct expr_expr_pair_option){};
        radius = round.value;
    }
    if (word < words.count || (radius.kind == EXPR_NUMBER && radius.number.value < 0.))
        return (struct expr_expr_pair_option){};
    return (struct expr_expr_pair_option){true, {inset.value, radius}};
}

// attrs.rs:81-104
bool attrs_result_arms(struct expr *value,
                       bool (*rewrite)(void *context, struct expr *, struct lower_error *error),
                       void *context, struct lower_error *error) {
    switch (value->kind) {
    case EXPR_TERNARY:
        TRY(attrs_result_arms(value->ternary.yes, rewrite, context, error));
        TRY(attrs_result_arms(value->ternary.no, rewrite, context, error));
        break;
    case EXPR_MATCH:
        TRY(attrs_result_arms(value->match.some, rewrite, context, error));
        TRY(attrs_result_arms(value->match.none, rewrite, context, error));
        break;
    case EXPR_ENUM_MATCH:
        EACH (arm, value->enum_match.arms)
            TRY(attrs_result_arms(&arm->body, rewrite, context, error));
        break;
    case EXPR_LET:
        TRY(attrs_result_arms(value->let.body, rewrite, context, error));
        break;
    case EXPR_TYPED:
        TRY(attrs_result_arms(value->typed.value, rewrite, context, error));
        break;
    default:
        TRY(rewrite(context, value, error));
        break;
    }
    return true;
}

// attrs.rs:109-124
const struct expr *attrs_style_fallback(const struct expr *value) {
    if (value->kind != EXPR_MATCH)
        return nullptr;
    const struct expr *subject = value->match.subject;
    const struct expr *some = value->match.some;
    const struct expr *none = value->match.none;
    bool absent = subject->kind == EXPR_TYPED && subject->typed.value->kind == EXPR_NONE;
    bool identity = some->kind == EXPR_IDENT && slice_equal(some->ident.name, value->match.var);
    bool clear = some->kind == EXPR_NONE;
    return absent && (identity || clear) && none->kind == EXPR_STR ? none : nullptr;
}

// attrs.rs:126-128
static bool attrs_is_string_list(const struct types_ty *ty) {
    const struct types_ty *item = nullptr;
    if (ty->kind == TYPES_TY_LIST)
        item = ty->list;
    else if (ty->kind == TYPES_TY_BOUNDED_LIST)
        item = ty->bounded_list.item;
    return item && (item->kind == TYPES_TY_STRING || item->kind == TYPES_TY_UNKNOWN);
}

// attrs.rs:132-137
bool attrs_is_button(struct slice tag, struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (slice_is(a->name, "role"))
            return a->value.kind == EXPR_STR && slice_is(a->value.str.text, "button");
    }
    return slice_is(tag, "button");
}

// attrs.rs:140-180
void attrs_drag_paths(const struct expr *files, struct drag_path_list *found) {
    struct slice text;
    bool whole;
    switch (files->kind) {
    case EXPR_STR:
        text = files->str.text;
        whole = true;
        break;
    case EXPR_TEMPLATE:
        if (!files->template.parts.count || files->template.parts.at[0].kind != TEMPLATE_PART_TEXT)
            return;
        text = files->template.parts.at[0].text;
        whole = files->template.parts.count == 1;
        break;
    case EXPR_LIST:
        EACH (item, files->list.items)
            attrs_drag_paths(item, found);
        return;
    case EXPR_TERNARY:
        attrs_drag_paths(files->ternary.yes, found);
        attrs_drag_paths(files->ternary.no, found);
        return;
    case EXPR_MATCH:
        attrs_drag_paths(files->match.some, found);
        attrs_drag_paths(files->match.none, found);
        return;
    case EXPR_ENUM_MATCH:
        EACH (arm, files->enum_match.arms)
            attrs_drag_paths(&arm->body, found);
        return;
    // `"app:/data/" + name`
    case EXPR_BINARY: {
        if (files->binary.op != BIN_OP_ADD)
            return;
        uint32_t first = found->count;
        attrs_drag_paths(files->binary.left, found);
        for (uint32_t i = first; i < found->count; i++)
            found->at[i].whole = false;
        return;
    }
    case EXPR_CALL:
        if (slice_is(files->call.name, "map") && files->call.args.count == 2
            && files->call.args.at[1].kind == EXPR_ARROW)
            attrs_drag_paths(files->call.args.at[1].arrow.body, found);
        else if ((slice_is(files->call.name, "filter") || slice_is(files->call.name, "sortBy"))
                 && files->call.args.count >= 1)
            attrs_drag_paths(&files->call.args.at[0], found);
        return;
    case EXPR_LET:
        attrs_drag_paths(files->let.body, found);
        return;
    case EXPR_TYPED:
        attrs_drag_paths(files->typed.value, found);
        return;
    default:
        return;
    }
    struct drag_path path = {.text = text, .whole = whole, .span = expr_span(files)};
    PUSH(found, path);
}

// attrs.rs:183-199
bool lower_lowerer_encode_drag_list(struct lower_lowerer *self, struct slice field, struct syntax_span span,
                                    const struct types_ty *ty, struct asm_ *asm_, uint16_t *depth,
                                    struct lower_error *error) {
    if (!attrs_is_string_list(ty))
        return error_err(TEXT("lower-attr-type"), format("{} takes a list of strings", field), span, error);
    return lower_lowerer_encode_list(self, asm_, span, depth, error);
}

// attrs.rs:201-220
static bool lower_lowerer_encode_list(struct lower_lowerer *self, struct asm_ *asm_, struct syntax_span span,
                                      uint16_t *depth, struct lower_error *error) {
    // Each string owns its terminator so [] and [""] stay distinct.
    struct label end = asm__label(asm_);
    asm__each_item(asm_, OPCODE_MAP, end);
    uint16_t base, next;
    TRY(error_next_local(depth, span, &base, error));
    TRY(error_next_local(depth, span, &next, error));
    asm__load_local(asm_, base);
    asm__call(asm_, STDLIB_ENCODE_URI_COMPONENT);
    asm__str(asm_, plan_builder_str(&self->b, TEXT("\n")));
    asm__simple(asm_, OPCODE_CONCAT);
    asm__place(asm_, end);
    asm__str(asm_, plan_builder_str(&self->b, TEXT("")));
    asm__call(asm_, STDLIB_JOIN);
    return true;
}

// attrs.rs:223-252
bool lower_lowerer_input_labels(struct lower_lowerer *self, struct slice tag, const struct ast_attr *a,
                                const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                                struct lower_error *error) {
    if (!slice_is(tag, "button"))
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("`-exact-input-labels` names a `button` for Voice Control. Move it to the `button`."),
            a->span, error);
    struct asm_ asm_ = asm__new();
    uint16_t depth = locals;
    struct types_ty ty;
    TRY(expr_compile(self, &asm_, &a->value, scope, &depth, &ty, error));
    if (!attrs_is_string_list(&ty)) {
        struct slice one = a->value.kind == EXPR_STR ? format("{:?}", a->value.str.text) : TEXT("\"Listen\"");
        return error_err(
            TEXT("lower-attr-type"),
            format("`-exact-input-labels` takes a list of names. Write `-exact-input-labels=[{}]`.", one),
            a->span, error);
    }
    TRY(lower_lowerer_encode_list(self, &asm_, a->span, &depth, error));
    *out = plan_builder_code(&self->b, asm_);
    return true;
}

static bool bind_transfer_field(struct slice name, enum generated_prop_id *prop) {
    EACH (entry, TRANSFER_FIELDS) {
        if (slice_equal(entry->first, name)) {
            *prop = entry->second;
            return true;
        }
    }
    return false;
}

static bool bind_transfer_has(const struct generated_prop_id_list *seen, enum generated_prop_id prop) {
    for (uint32_t i = 0; i < seen->count; i++) {
        if (seen->at[i] == prop)
            return true;
    }
    return false;
}

// attrs.rs:254-347
bool lower_lowerer_bind_transfer(struct lower_lowerer *self, const struct ast_attr *a,
                                 const struct types_scope *scope, uint16_t locals,
                                 struct bindings_row_list *bindings, struct lower_error *error) {
    const struct slice guide =
        TEXT("use DataTransfer(text=...) with optional html, pictures for html and paired type and data, "
             "DataTransfer(type=..., data=...) for an item that stays in the app, or DataTransfer(files=..., "
             "names=...)");
    if (a->value.kind != EXPR_CALL || !slice_is(a->value.call.name, "DataTransfer"))
        return error_err(TEXT("lower-attr-value"), guide, a->span, error);
    struct generated_prop_id_list seen = {};
    bool local_type = false;
    struct syntax_span_option moves = {};
    EACH (field, a->value.call.args) {
        if (field->kind != EXPR_NAMED_ARG)
            return error_err(TEXT("lower-attr-value"), guide, expr_span(field), error);
        struct slice key = field->named_arg.name;
        const struct expr *value = field->named_arg.value;
        struct syntax_span span = field->named_arg.span;
        enum generated_prop_id prop;
        if (!bind_transfer_field(key, &prop))
            return error_err(TEXT("lower-attr-value"),
                             format("unsupported transfer field `{}`, {}", key, guide), span, error);
        if (bind_transfer_has(&seen, prop))
            return error_err(TEXT("lower-attr-value"), format("duplicate transfer field `{}`", key), span,
                             error);
        PUSH(&seen, prop);
        switch (prop) {
        case GENERATED_PROP_ID_TRANSFER_TYPE:
            local_type = value->kind == EXPR_STR && slice_starts(value->str.text, TEXT("x-exact/"))
                         && controls_drop_token(value->str.text);
            break;
        // The default needs no column.
        case GENERATED_PROP_ID_TRANSFER_EFFECT:
            if (value->kind == EXPR_STR && slice_is(value->str.text, "copy"))
                continue;
            moves = (struct syntax_span_option){true, span};
            break;
        default:
            break;
        }
        if (prop == GENERATED_PROP_ID_TRANSFER_FILES && self->sites) {
            PUSH(&self->sites->drag_files, expr_span(value));
            attrs_drag_paths(value, &self->sites->drag_paths);
        }
        struct plan_code code;
        if (prop == GENERATED_PROP_ID_TRANSFER_PICTURES || prop == GENERATED_PROP_ID_TRANSFER_FILES
            || prop == GENERATED_PROP_ID_TRANSFER_NAMES) {
            struct asm_ asm_ = asm__new();
            uint16_t depth = locals;
            struct types_ty ty;
            TRY(expr_compile(self, &asm_, value, scope, &depth, &ty, error));
            TRY(lower_lowerer_encode_drag_list(self, key, span, &ty, &asm_, &depth, error));
            code = plan_builder_code(&self->b, asm_);
        } else {
            TRY(attrs_compile_positional_prop(self, a->name, value, prop, scope, locals, &code, error));
        }
        PUSH(bindings, lower_prop_row(prop, code, a->written));
    }
    RETAIN(prop, &seen, *prop != GENERATED_PROP_ID_TRANSFER_EFFECT);
    // The absence of a public field decides, so an empty text never makes an export private.
    if (seen.count == 2 && bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_TYPE)
        && bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_DATA)) {
        if (!local_type)
            return error_err(TEXT("lower-attr-value"),
                             TEXT("write the type of an item that stays in the app as a literal, such as "
                                  "type=\"x-exact/card\""),
                             a->span, error);
        return true;
    }
    if (moves.some)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("an item can move only inside the app. Remove its text, html, pictures or "
                              "files and keep type and data, or remove effectAllowed"),
                         moves.value, error);
    bool files = bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_FILES)
                 || bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_NAMES);
    bool valid;
    if (files) {
        valid = seen.count == 2 && bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_FILES)
                && bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_NAMES);
    } else {
        valid = bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_TEXT)
                && (!bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_PICTURES)
                    || bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_HTML))
                && bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_TYPE)
                       == bind_transfer_has(&seen, GENERATED_PROP_ID_TRANSFER_DATA);
    }
    if (!valid)
        return error_err(TEXT("lower-attr-value"), guide, a->span, error);
    return true;
}
