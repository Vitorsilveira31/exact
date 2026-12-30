// contract/lower/src/var_tokens/scoped.rs
#include "../lower.h"

static struct expr_option scoped_constant_number(const struct expr *value);

LIST(scoped_option_pairs, struct expr_bool_pair);

static bool scoped_is_declared(void *context, struct slice name) {
    const struct properties *properties = context;
    return slice_slice_syntax_span_pair_map_has(properties->declarations, name);
}

static bool scoped_any_span(void *context, struct syntax_span span) {
    (void)context;
    (void)span;
    return true;
}

static struct expr *scoped_box(struct expr value) {
    return BOX(value);
}

static struct expr scoped_some(struct expr value, struct syntax_span span) {
    return (struct expr){.kind = EXPR_SOME, .some = {scoped_box(value), span}};
}

static struct expr scoped_ternary(struct expr condition, struct expr yes, struct expr no,
                                  struct syntax_span span) {
    return (struct expr){.kind = EXPR_TERNARY,
                         .ternary = {scoped_box(condition), scoped_box(yes), scoped_box(no), span}};
}

static struct expr scoped_match(struct expr subject, struct slice var, struct expr some, struct expr none,
                                struct syntax_span span) {
    return (struct expr){.kind = EXPR_MATCH,
                         .match = {scoped_box(subject), var, scoped_box(some), scoped_box(none), span}};
}

// `Expr::Template(vec![TemplatePart::Expr(e)], span)`.
static struct expr scoped_as_text(struct expr e, struct syntax_span span) {
    struct template_part_list parts = {};
    PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_EXPR, .expr = e}));
    return (struct expr){.kind = EXPR_TEMPLATE, .template = {parts, span}};
}

// A text whose quote state starts fresh, as `self.text(s, span, end, &mut None)`.
static bool scoped_text_fresh(struct scoped_resolver *self, struct slice s, struct syntax_span span,
                              size_t end, struct expr *out, struct lower_error *error) {
    struct scalar_option quote = {};
    return scoped_resolver_text(self, s, span, end, &quote, out, error);
}

// Whether `test` names `@exact_rm` at any depth.
static bool scoped_names_rm_resource(const struct expr *test) {
    struct expr_ref_list refs = expr_walk(test);
    EACH (part, refs)
        if ((*part)->kind == EXPR_IDENT && slice_equal((*part)->ident.name, EXACT_RM_RESOURCE))
            return true;
    return false;
}

static bool scoped_active_has(struct scoped_resolver *self, struct size_slice_pair key) {
    EACH (pair, self->active)
        if (size_slice_pair_equal(*pair, key))
            return true;
    return false;
}

// Translates a pending property's value, declares it as a derive, and gives its index and type. The
// caller sets the arm and instance around the call.
static bool scoped_bind_pending(struct lower_lowerer *l, const struct scoped_pending *pending,
                                struct slice name, struct syntax_span span, uint32_t *index,
                                struct types_ty *ty, struct lower_error *error) {
    struct plan_code_types_ty_pair typed = {};
    if (!lower_lowerer_typed_code(l, &pending->value, &pending->scope, pending->locals, &typed, error))
        return false;
    struct slice key = format("$css{}_{}", l->derives.count, name);
    struct u32_u32_pair row = {};
    if (pending->arm.some) {
        if (!lower_lowerer_push_unsettled_derive(l, key, &typed.second, typed.first, pending->arm, span, &row,
                                                 error))
            return false;
    } else {
        if (!lower_lowerer_push_view_derive(l, key, &typed.second, typed.first, span, &row, error))
            return false;
        PUSH(&l->sharing.properties.settled, row.second);
    }
    *index = row.first;
    *ty = typed.second;
    return true;
}

// scoped.rs:341-379
bool scoped_resolver_property(struct scoped_resolver *self, size_t i, struct slice name,
                              struct expr_types_ty_pair_option *out, struct lower_error *error) {
    struct lower_lowerer *l = self->lower;
    *out = (struct expr_types_ty_pair_option){};
    struct scoped_property *entry = slice_scoped_property_map_get(l->sharing.properties.stack.at[i], name);
    if (!entry)
        return true;
    if (entry->kind == SCOPED_PROPERTY_BOUND) {
        *out = (struct expr_types_ty_pair_option){
            true, {expr_clone(&entry->bound.first), types_ty_clone(&entry->bound.second)}};
        return true;
    }
    uint32_t index = 0;
    struct types_ty ty = {};
    struct syntax_span span = {};
    if (entry->kind == SCOPED_PROPERTY_SHARED) {
        index = entry->shared.first;
        ty = types_ty_clone(&entry->shared.second);
        span = entry->shared.third;
    } else {
        struct scoped_pending *pending = entry->pending;
        span = expr_span(&pending->value);
        struct u32_option previous_arm = l->sharing.arm;
        uint32_t previous_instance = l->sharing.instance;
        l->sharing.arm = pending->arm;
        l->sharing.instance = pending->instance;
        bool bound = scoped_bind_pending(l, pending, name, span, &index, &ty, error);
        l->sharing.arm = previous_arm;
        l->sharing.instance = previous_instance;
        if (!bound)
            return false;
        struct scoped_property shared = {.kind = SCOPED_PROPERTY_SHARED,
                                         .shared = {index, types_ty_clone(&ty), span}};
        slice_scoped_property_map_put(&l->sharing.properties.stack.at[i], name, shared);
    }
    struct slice key = format("$css{}", index);
    PUSH(&self->names, {key, (struct ref){.kind = REF_DERIVE, .derive = index}, types_ty_clone(&ty)});
    *out = (struct expr_types_ty_pair_option){true,
                                              {(struct expr){.kind = EXPR_IDENT, .ident = {key, span}}, ty}};
    return true;
}

// scoped.rs:381-455
bool scoped_resolver_expr(struct scoped_resolver *self, struct expr *e, size_t end,
                          struct lower_error *error) {
    switch (e->kind) {
    case EXPR_STR:
        return scoped_text_fresh(self, e->str.text, e->str.span, end, e, error);
    case EXPR_TEMPLATE: {
        bool as_text = self->as_text;
        self->as_text = true;
        struct scalar_option quote = {};
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT) {
                struct expr next = {};
                TRY(scoped_resolver_text(self, part->text, e->template.span, end, &quote, &next, error));
                if (next.kind != EXPR_STR || !slice_equal(next.str.text, part->text)) {
                    part->kind = TEMPLATE_PART_EXPR;
                    part->expr = next;
                }
            } else if (part->kind == TEMPLATE_PART_EXPR && !quote.some) {
                TRY(scoped_resolver_expr(self, &part->expr, end, error));
            }
        }
        self->as_text = as_text;
        return true;
    }
    case EXPR_TERNARY:
        if (scoped_names_rm_resource(e->ternary.condition)
            && var_tokens_mentions(e->ternary.yes, scoped_any_span, nullptr))
            return error_err(TEXT("lower-attr-value"),
                             TEXT("Move this custom property read outside `@media`."),
                             expr_span(e->ternary.yes), error);
        TRY(scoped_resolver_expr(self, e->ternary.yes, end, error));
        return scoped_resolver_expr(self, e->ternary.no, end, error);
    case EXPR_BINARY:
        if (e->binary.op == BIN_OP_ADD) {
            bool as_text = self->as_text;
            self->as_text = true;
            TRY(scoped_resolver_expr(self, e->binary.left, end, error));
            TRY(scoped_resolver_expr(self, e->binary.right, end, error));
            self->as_text = as_text;
        }
        return true;
    case EXPR_MATCH:
        TRY(scoped_resolver_expr(self, e->match.subject, end, error));
        TRY(scoped_resolver_expr(self, e->match.some, end, error));
        return scoped_resolver_expr(self, e->match.none, end, error);
    case EXPR_LET:
        TRY(scoped_resolver_expr(self, e->let.value, end, error));
        return scoped_resolver_expr(self, e->let.body, end, error);
    case EXPR_ENUM_MATCH:
        EACH (arm, e->enum_match.arms) {
            TRY(scoped_resolver_expr(self, &arm->body, end, error));
        }
        return true;
    case EXPR_TYPED:
        return scoped_resolver_expr(self, e->typed.value, end, error);
    case EXPR_SOME:
        return scoped_resolver_expr(self, e->some.value, end, error);
    case EXPR_UNARY:
        return true;
    default: {
        struct slice_option name = scoped_reference(e, scoped_is_declared, &self->lower->sharing.properties);
        if (name.some)
            return error_err(
                TEXT("lower-attr-value"),
                format("A style row{} passes `var(--{})` to a function or a list, which cannot take the "
                       "property's value. Write `var(--{})` as the text of the row.",
                       sharing_component(&self->lower->sharing), name.value, name.value),
                expr_span(e), error);
        return true;
    }
    }
}

// scoped.rs:457-506
bool scoped_resolver_text(struct scoped_resolver *self, struct slice s, struct syntax_span span, size_t end,
                          struct scalar_option *quote, struct expr *out, struct lower_error *error) {
    if (s.length + 1 > self->budget)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Split this custom property value. Substitution exceeds 16 MiB."), span, error);
    self->budget -= s.length + 1;
    struct template_part_list parts = {};
    size_t from = 0;
    struct var_tokens_found_list found = var_tokens_calls(s, false, quote);
    EACH (call, found) {
        if (call->kind != VAR_TOKENS_FOUND_CALL || var_tokens_host_property(call->call.name))
            continue;
        size_t start = call->call.at.start;
        size_t finish = call->call.at.end;
        bool whole = start == 0 && finish == s.length;
        bool as_text = self->as_text;
        self->as_text = self->as_text || !whole;
        struct expr value = {};
        TRY(scoped_resolver_read(self, call->call.name, call->call.fallback, span, end, &value, error));
        self->as_text = as_text;
        if (whole) {
            *out = value;
            return true;
        }
        if (from < start)
            PUSH(&parts,
                 ((struct template_part){.kind = TEMPLATE_PART_TEXT, .text = slice_range(s, from, start)}));
        PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_EXPR, .expr = value}));
        if (finish < s.length) {
            uint32_t next = finish;
            if (var_tokens_adjacent(next_code_point(s, &next)))
                PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_TEXT, .text = TEXT(" ")}));
        }
        from = finish;
    }
    if (from == 0) {
        *out = (struct expr){.kind = EXPR_STR, .str = {s, span}};
        return true;
    }
    if (from < s.length)
        PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_TEXT, .text = slice_from(s, from)}));
    struct expr result = {.kind = EXPR_TEMPLATE, .template = {parts, span}};
    struct slice_option constant = values_constant_text(&result);
    if (constant.some)
        *out = (struct expr){.kind = EXPR_STR, .str = {constant.value, span}};
    else
        *out = result;
    return true;
}

// scoped.rs:508-636
bool scoped_resolver_read(struct scoped_resolver *self, struct slice name, struct slice_option fallback,
                          struct syntax_span span, size_t end, struct expr *out, struct lower_error *error) {
    if (self->active.count >= 64)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Shorten this chain of custom properties to 64 levels."), span, error);
    struct scoped_option_pairs options = {};
    bool found = false;
    struct expr_option result = {};
    for (size_t i = end; i-- > 0;) {
        struct expr_types_ty_pair_option prop = {};
        TRY(scoped_resolver_property(self, i, name, &prop, error));
        if (!prop.some)
            continue;
        found = true;
        struct expr value = prop.value.first;
        struct types_ty ty = prop.value.second;
        if (value.kind == EXPR_NONE || (value.kind == EXPR_STR && value.str.text.length == 0))
            continue;
        struct size_slice_pair key = {i, name};
        if (scoped_active_has(self, key))
            return error_err(TEXT("lower-attr-value"),
                             format("Break the custom property cycle at `--{}`.", name), expr_span(&value),
                             error);
        PUSH(&self->active, key);
        TRY(scoped_resolver_expr(self, &value, i + 1, error));
        POP(&self->active);
        if (ty.kind == TYPES_TY_STRING
            || (ty.kind == TYPES_TY_OPTION && ty.option->kind == TYPES_TY_STRING)) {
            bool optional = ty.kind != TYPES_TY_STRING;
            struct expr empty = {.kind = EXPR_STR, .str = {(struct slice){}, span}};
            if (optional)
                empty = scoped_some(empty, span);
            struct expr test = {
                .kind = EXPR_BINARY,
                .binary = {BIN_OP_EQ, scoped_box(expr_clone(&value)), scoped_box(empty), span}};
            struct expr present = optional ? value : scoped_some(value, span);
            struct expr none = {.kind = EXPR_NONE, .none = span};
            struct expr subject = scoped_ternary(test, none, present, span);
            PUSH(&options, ((struct expr_bool_pair){subject, false}));
        } else if (ty.kind == TYPES_TY_OPTION) {
            PUSH(&options, ((struct expr_bool_pair){value, ty.option->kind == TYPES_TY_NUMBER}));
        } else {
            result = (struct expr_option){true, value};
            break;
        }
    }
    // CSS counts references in a declaration's unused fallback in its cycle.
    if (self->active.count && (result.some || slice_set_has(self->lower->sharing.properties.design, name))) {
        if (fallback.some) {
            struct expr unused = {};
            TRY(scoped_text_fresh(self, fallback.value, span, end, &unused, error));
        }
    }
    struct expr value = {};
    if (result.some) {
        value = result.value;
    } else if (slice_set_has(self->lower->sharing.properties.design, name)) {
        value = (struct expr){.kind = EXPR_STR, .str = {name, span}};
    } else if (fallback.some) {
        PUSH(&self->active, ((struct size_slice_pair){end, name}));
        TRY(scoped_text_fresh(self, fallback.value, span, end, &value, error));
        POP(&self->active);
    } else if (found) {
        value = (struct expr){.kind = EXPR_STR, .str = {TEXT("unset"), span}};
    } else {
        struct slice location = {};
        struct slice_syntax_span_pair *declared =
            slice_slice_syntax_span_pair_map_get(self->lower->sharing.properties.declarations, name);
        if (declared)
            location = format(" Its declaration in `{}` on line {} is outside this branch.", declared->first,
                              declared->second.line);
        return error_err(
            TEXT("forma-unknown-token"),
            format("Declare `--{}` on this element or an ancestor, or supply a fallback.{}", name, location),
            span, error);
    }
    if (self->as_text && options.count && value.kind != EXPR_STR)
        value = scoped_as_text(value, span);
    EACH_BACK (option, options) {
        struct expr subject = option->first;
        bool number = option->second;
        struct slice var = TEXT("$value");
        struct expr some = {.kind = EXPR_IDENT, .ident = {var, span}};
        if (number) {
            struct expr_option plain = scoped_constant_number(&value);
            if (plain.some && !self->as_text)
                value = plain.value;
            else if (self->as_text || value.kind != EXPR_MATCH)
                some = scoped_as_text(some, span);
        }
        value = scoped_match(subject, var, some, value, span);
    }
    *out = value;
    return true;
}

// scoped.rs:640-647
// A constant as the number it is, or `none` for `unset`.
static struct expr_option scoped_constant_number(const struct expr *value) {
    if (value->kind == EXPR_NUMBER || value->kind == EXPR_NONE)
        return (struct expr_option){true, expr_clone(value)};
    if (value->kind != EXPR_STR)
        return (struct expr_option){};
    if (slice_is(value->str.text, "unset"))
        return (struct expr_option){true, {.kind = EXPR_NONE, .none = value->str.span}};
    struct f64_option number = num_css_f64(value->str.text);
    if (!number.some)
        return (struct expr_option){};
    return (struct expr_option){true, {.kind = EXPR_NUMBER, .number = {number.value, value->str.span}}};
}
