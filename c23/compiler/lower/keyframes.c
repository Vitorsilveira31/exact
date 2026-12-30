// contract/lower/src/keyframes.rs
#include "lower.h"

enum : size_t { FOLD_DEPTH = 16 };

static bool keyframes_budget_check_string_false(struct keyframes_budget *self, size_t len);
static bool keyframes_budget_check_string_true(struct keyframes_budget *self, size_t len);
static struct slice_option keyframes_literal_part(const struct template_part *part);

static struct fn_decl_ref_expr_ref_pair_option keyframes_find_fn(void *context, struct slice name) {
    const struct fn_decl_list *fns = context;
    EACH (f, *fns) {
        if (slice_equal(f->name, name))
            return (struct fn_decl_ref_expr_ref_pair_option){true, {f, &f->body}};
    }
    return (struct fn_decl_ref_expr_ref_pair_option){};
}

// keyframes.rs:16-28
struct slice_option keyframes_constant(const struct expr *e, struct fn_decl_list fns) {
    struct keyframes_budget remaining = keyframes_budget_new();
    struct slice_keyframes_constant_pair_list env = {};
    struct keyframes_constant_option folded =
        keyframes_fold_false(e, keyframes_find_fn, &fns, &env, 0, &remaining);
    if (!folded.some)
        return (struct slice_option){};
    return (struct slice_option){true, fold_string_into_string(keyframes_text(folded.value))};
}

// keyframes.rs:32-37
struct slice_option keyframes_separator(struct slice value) {
    for (uint32_t i = 0; i < value.length;) {
        uint32_t c = next_code_point(value, &i);
        if (c == ';' || c == '}')
            return (struct slice_option){
                true,
                format("an attribute holds one value, with no `{}`; write each property as its own attribute",
                       CHAR(c))};
    }
    return (struct slice_option){};
}

// keyframes.rs:41-50
struct slice_option keyframes_constant_template(const struct expr *e,
                                                struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context,
                                                                                               struct slice),
                                                void *context) {
    if (e->kind != EXPR_TEMPLATE)
        return (struct slice_option){};
    struct keyframes_budget remaining = keyframes_budget_new();
    struct slice_keyframes_constant_pair_list env = {};
    struct keyframes_constant_option folded = keyframes_fold_false(e, fns, context, &env, 0, &remaining);
    if (!folded.some)
        return (struct slice_option){};
    return (struct slice_option){true, fold_string_into_string(keyframes_text(folded.value))};
}

// keyframes.rs:54-65
struct slice_option keyframes_computed_string(const struct expr *e,
                                              struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context,
                                                                                             struct slice),
                                              void *context) {
    if (e->kind != EXPR_TEMPLATE && e->kind != EXPR_CALL && e->kind != EXPR_BINARY)
        return (struct slice_option){};
    struct keyframes_budget remaining = keyframes_budget_new();
    struct slice_keyframes_constant_pair_list env = {};
    struct keyframes_constant_option folded = keyframes_fold_true(e, fns, context, &env, 0, &remaining);
    if (!folded.some || folded.value.kind != KEYFRAMES_CONSTANT_STR)
        return (struct slice_option){};
    return (struct slice_option){true, fold_string_into_string(folded.value.str)};
}

// keyframes.rs:68-84
bool keyframes_condition(const struct expr *e,
                         struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice),
                         void *context, struct bool_option *out, enum keyframes_limit *error) {
    struct keyframes_budget remaining = keyframes_budget_new();
    struct slice_keyframes_constant_pair_list env = {};
    struct keyframes_constant_option folded = keyframes_fold_true(e, fns, context, &env, 0, &remaining);
    if (remaining.exhausted.some) {
        *error = remaining.exhausted.value;
        return false;
    }
    *out = (struct bool_option){};
    if (folded.some && folded.value.kind == KEYFRAMES_CONSTANT_BOOL)
        *out = (struct bool_option){true, folded.value.bool_};
    return true;
}

// keyframes.rs:108-118
struct slice keyframes_limit_diagnostic(enum keyframes_limit self, struct syntax_span span) {
    struct slice spent = {};
    switch (self) {
    case KEYFRAMES_LIMIT_VISITS:
        spent = TEXT("visits");
        break;
    case KEYFRAMES_LIMIT_DEPTH:
        spent = TEXT("depth");
        break;
    case KEYFRAMES_LIMIT_BYTES:
        spent = TEXT("bytes");
        break;
    }
    return format(
        "condition at {}:{} exceeded the SVG fold budget (spent {}; limits: {} visits, {} active function "
        "bodies, {} bytes per string result)",
        span.line, span.col, spent, FOLD_STEPS, FOLD_DEPTH, MAX_STRING);
}

// keyframes.rs:130-139
struct keyframes_budget keyframes_budget_new(void) {
    return (struct keyframes_budget){.steps = FOLD_STEPS};
}

// keyframes.rs:141-147
bool keyframes_budget_visit(struct keyframes_budget *self, size_t count) {
    if (count > self->steps)
        return keyframes_budget_decline_unit(self, KEYFRAMES_LIMIT_VISITS);
    self->steps -= count;
    return true;
}

// keyframes.rs:149-158
static bool keyframes_budget_check_string_false(struct keyframes_budget *self, size_t len) {
    (void)self;
    (void)len;
    return true;
}

// keyframes.rs:149-158
static bool keyframes_budget_check_string_true(struct keyframes_budget *self, size_t len) {
    if (len > MAX_STRING)
        return keyframes_budget_decline_unit(self, KEYFRAMES_LIMIT_BYTES);
    return true;
}

// The string limit applies to the SVG fold only.
static bool keyframes_check_string(bool svg, struct keyframes_budget *self, size_t len) {
    return svg ? keyframes_budget_check_string_true(self, len)
               : keyframes_budget_check_string_false(self, len);
}

// keyframes.rs:160-165
void keyframes_budget_constructed(struct keyframes_budget *self, size_t _bytes) {
    (void)self;
    (void)_bytes;
}

// keyframes.rs:167-170
struct keyframes_constant_option keyframes_budget_decline_keyframes_constant(struct keyframes_budget *self,
                                                                             enum keyframes_limit limit) {
    self->exhausted = (struct keyframes_limit_option){true, limit};
    return (struct keyframes_constant_option){};
}

// keyframes.rs:167-170
bool keyframes_budget_decline_unit(struct keyframes_budget *self, enum keyframes_limit limit) {
    self->exhausted = (struct keyframes_limit_option){true, limit};
    return false;
}

// keyframes.rs:182-188
struct slice_option fold_string_contiguous(const struct fold_string *self) {
    if (self->kind == FOLD_STRING_LITERAL_TEMPLATE)
        return (struct slice_option){};
    return (struct slice_option){true, self->kind == FOLD_STRING_BUILT ? self->built : self->borrowed};
}

// keyframes.rs:190-195
size_t fold_string_len(const struct fold_string *self) {
    if (self->kind == FOLD_STRING_LITERAL_TEMPLATE)
        return self->literal_template.second;
    return fold_string_contiguous(self).value.length;
}

// keyframes.rs:197-207
struct slice_list fold_string_parts(const struct fold_string *self) {
    struct slice_list out = {};
    struct slice_option text = fold_string_contiguous(self);
    if (text.some)
        PUSH(&out, text.value);
    if (self->kind == FOLD_STRING_LITERAL_TEMPLATE) {
        EACH (part, self->literal_template.first)
            PUSH(&out, keyframes_literal_part(part).value);
    }
    return out;
}

// keyframes.rs:209-213
void fold_string_append_to(const struct fold_string *self, struct builder *out) {
    struct slice_option text = fold_string_contiguous(self);
    if (text.some)
        put(out, text.value);
    if (self->kind == FOLD_STRING_LITERAL_TEMPLATE) {
        EACH (part, self->literal_template.first)
            put(out, keyframes_literal_part(part).value);
    }
}

// keyframes.rs:215-220
struct slice fold_string_into_string(struct fold_string self) {
    if (self.kind == FOLD_STRING_BUILT)
        return self.built;
    if (self.kind == FOLD_STRING_BORROWED)
        return self.borrowed;
    struct builder out = {};
    fold_string_append_to(&self, &out);
    return built(&out);
}

// keyframes.rs:224-233
bool fold_string_equal(const struct fold_string *self, const struct fold_string *other) {
    if (fold_string_len(self) != fold_string_len(other))
        return false;
    struct slice_option a = fold_string_contiguous(self);
    struct slice_option b = fold_string_contiguous(other);
    if (a.some && b.some)
        return slice_equal(a.value, b.value);
    return slice_equal(fold_string_into_string(*self), fold_string_into_string(*other));
}

// keyframes.rs:236-241
static struct slice_option keyframes_literal_part(const struct template_part *part) {
    if (part->kind == TEMPLATE_PART_TEXT)
        return (struct slice_option){true, part->text};
    if (part->kind == TEMPLATE_PART_EXPR && part->expr.kind == EXPR_STR)
        return (struct slice_option){true, part->expr.str.text};
    return (struct slice_option){};
}

static struct keyframes_constant_option keyframes_some(struct keyframes_constant c) {
    return (struct keyframes_constant_option){true, c};
}

// keyframes.rs:248-397
static struct keyframes_constant_option keyframes_fold(
    bool svg, const struct expr *e,
    struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice), void *context,
    struct slice_keyframes_constant_pair_list *env, size_t depth, struct keyframes_budget *remaining) {
    if (!keyframes_budget_visit(remaining, 1))
        return (struct keyframes_constant_option){};
    switch (e->kind) {
    case EXPR_STR:
        return keyframes_some((struct keyframes_constant){
            KEYFRAMES_CONSTANT_STR, .str = {FOLD_STRING_BORROWED, .borrowed = e->str.text}});
    case EXPR_NUMBER:
        return keyframes_some(
            (struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = e->number.value});
    case EXPR_BOOL:
        return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = e->bool_.value});
    case EXPR_IDENT:
        for (uint32_t i = env->count; i-- > 0;) {
            if (slice_equal(env->at[i].first, e->ident.name))
                return keyframes_some(env->at[i].second);
        }
        return (struct keyframes_constant_option){};
    case EXPR_TEMPLATE: {
        struct template_part_list parts = e->template.parts;
        // Between interpolations there is at most one text part.
        if (svg && parts.count / 2 > remaining->steps)
            return keyframes_budget_decline_keyframes_constant(remaining, KEYFRAMES_LIMIT_VISITS);
        if (svg) {
            size_t len = 0, visits = 0;
            bool literal = true;
            EACH (part, parts) {
                visits += part->kind == TEMPLATE_PART_EXPR ? 1 : 0;
                struct slice_option text = keyframes_literal_part(part);
                if (!text.some) {
                    literal = false;
                    break;
                }
                len += text.value.length;
            }
            if (literal) {
                if (!keyframes_budget_visit(remaining, visits))
                    return (struct keyframes_constant_option){};
                return keyframes_some((struct keyframes_constant){
                    KEYFRAMES_CONSTANT_STR,
                    .str = {FOLD_STRING_LITERAL_TEMPLATE, .literal_template = {parts, len}}});
            }
        }
        if (parts.count == 0)
            return keyframes_some((struct keyframes_constant){
                KEYFRAMES_CONSTANT_STR, .str = {FOLD_STRING_BORROWED, .borrowed = TEXT("")}});
        struct builder out = {};
        for (uint32_t i = 0; i < parts.count; i++) {
            const struct template_part *part = &parts.at[i];
            struct fold_string value;
            if (part->kind == TEMPLATE_PART_TEXT) {
                value = (struct fold_string){FOLD_STRING_BORROWED, .borrowed = part->text};
            } else {
                struct keyframes_constant_option folded =
                    keyframes_fold(svg, &part->expr, fns, context, env, depth, remaining);
                if (!folded.some)
                    return (struct keyframes_constant_option){};
                value = keyframes_text(folded.value);
            }
            if (i == 0 && parts.count == 1)
                return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_STR, .str = value});
            if (i > 0 && !keyframes_check_string(svg, remaining, out.length + fold_string_len(&value)))
                return (struct keyframes_constant_option){};
            fold_string_append_to(&value, &out);
        }
        return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_STR,
                                                          .str = {FOLD_STRING_BUILT, .built = built(&out)}});
    }
    case EXPR_TERNARY: {
        struct keyframes_constant_option condition =
            keyframes_fold(svg, e->ternary.condition, fns, context, env, depth, remaining);
        if (!condition.some || condition.value.kind != KEYFRAMES_CONSTANT_BOOL)
            return (struct keyframes_constant_option){};
        const struct expr *taken = condition.value.bool_ ? e->ternary.yes : e->ternary.no;
        return keyframes_fold(svg, taken, fns, context, env, depth, remaining);
    }
    case EXPR_LET: {
        struct keyframes_constant_option value =
            keyframes_fold(svg, e->let.value, fns, context, env, depth, remaining);
        if (!value.some)
            return (struct keyframes_constant_option){};
        PUSH(env, {e->let.name, value.value});
        struct keyframes_constant_option result =
            keyframes_fold(svg, e->let.body, fns, context, env, depth, remaining);
        (void)POP(env);
        return result;
    }
    case EXPR_UNARY: {
        struct keyframes_constant_option operand =
            keyframes_fold(svg, e->unary.operand, fns, context, env, depth, remaining);
        if (!operand.some)
            return (struct keyframes_constant_option){};
        if (e->unary.op == UN_OP_NEG && operand.value.kind == KEYFRAMES_CONSTANT_NUMBER)
            return keyframes_some(
                (struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = -operand.value.number});
        if (e->unary.op == UN_OP_NOT && operand.value.kind == KEYFRAMES_CONSTANT_BOOL)
            return keyframes_some(
                (struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = !operand.value.bool_});
        return (struct keyframes_constant_option){};
    }
    case EXPR_BINARY: {
        struct keyframes_constant_option left_folded =
            keyframes_fold(svg, e->binary.left, fns, context, env, depth, remaining);
        if (!left_folded.some)
            return (struct keyframes_constant_option){};
        struct keyframes_constant a = left_folded.value;
        enum bin_op op = e->binary.op;
        // The runtime does not evaluate a short-circuited operand.
        if (svg) {
            if (op == BIN_OP_AND && a.kind == KEYFRAMES_CONSTANT_BOOL && !a.bool_)
                return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = false});
            if (op == BIN_OP_OR && a.kind == KEYFRAMES_CONSTANT_BOOL && a.bool_)
                return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = true});
        }
        struct keyframes_constant_option right_folded =
            keyframes_fold(svg, e->binary.right, fns, context, env, depth, remaining);
        if (!right_folded.some)
            return (struct keyframes_constant_option){};
        struct keyframes_constant b = right_folded.value;
        if (op == BIN_OP_ADD && a.kind == KEYFRAMES_CONSTANT_STR && b.kind == KEYFRAMES_CONSTANT_STR) {
            size_t len = fold_string_len(&a.str) + fold_string_len(&b.str);
            if (!keyframes_check_string(svg, remaining, len))
                return (struct keyframes_constant_option){};
            struct builder out = {};
            fold_string_append_to(&a.str, &out);
            fold_string_append_to(&b.str, &out);
            return keyframes_some((struct keyframes_constant){
                KEYFRAMES_CONSTANT_STR, .str = {FOLD_STRING_BUILT, .built = built(&out)}});
        }
        if (op == BIN_OP_EQ)
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL,
                                                              .bool_ = keyframes_constant_equal(&a, &b)});
        if (op == BIN_OP_NE)
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL,
                                                              .bool_ = !keyframes_constant_equal(&a, &b)});
        if (op == BIN_OP_AND && a.kind == KEYFRAMES_CONSTANT_BOOL && b.kind == KEYFRAMES_CONSTANT_BOOL)
            return keyframes_some(
                (struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = a.bool_ && b.bool_});
        if (op == BIN_OP_OR && a.kind == KEYFRAMES_CONSTANT_BOOL && b.kind == KEYFRAMES_CONSTANT_BOOL)
            return keyframes_some(
                (struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = a.bool_ || b.bool_});
        if (a.kind != KEYFRAMES_CONSTANT_NUMBER || b.kind != KEYFRAMES_CONSTANT_NUMBER)
            return (struct keyframes_constant_option){};
        double x = a.number, y = b.number;
        switch (op) {
        case BIN_OP_ADD:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = x + y});
        case BIN_OP_SUB:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = x - y});
        case BIN_OP_MUL:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = x * y});
        case BIN_OP_DIV:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = x / y});
        case BIN_OP_REM:
            return keyframes_some(
                (struct keyframes_constant){KEYFRAMES_CONSTANT_NUMBER, .number = fmod(x, y)});
        case BIN_OP_LT:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = x < y});
        case BIN_OP_LE:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = x <= y});
        case BIN_OP_GT:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = x > y});
        case BIN_OP_GE:
            return keyframes_some((struct keyframes_constant){KEYFRAMES_CONSTANT_BOOL, .bool_ = x >= y});
        default:
            return (struct keyframes_constant_option){};
        }
    }
    case EXPR_CALL: {
        if (depth == FOLD_DEPTH)
            return keyframes_budget_decline_keyframes_constant(remaining, KEYFRAMES_LIMIT_DEPTH);
        struct fn_decl_ref_expr_ref_pair_option found = fns(context, e->call.name);
        if (!found.some)
            return (struct keyframes_constant_option){};
        const struct fn_decl *f = found.value.first;
        if (f->params.count != e->call.args.count)
            return (struct keyframes_constant_option){};
        struct slice_keyframes_constant_pair_list bound = {};
        for (uint32_t i = 0; i < f->params.count; i++) {
            struct keyframes_constant_option arg =
                keyframes_fold(svg, &e->call.args.at[i], fns, context, env, depth, remaining);
            if (!arg.some)
                return (struct keyframes_constant_option){};
            PUSH(&bound, {f->params.at[i].name, arg.value});
        }
        return keyframes_fold(svg, found.value.second, fns, context, &bound, depth + 1, remaining);
    }
    default:
        return (struct keyframes_constant_option){};
    }
}

// keyframes.rs:248-397
struct keyframes_constant_option keyframes_fold_false(
    const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice),
    void *context, struct slice_keyframes_constant_pair_list *env, size_t depth,
    struct keyframes_budget *remaining) {
    return keyframes_fold(false, e, fns, context, env, depth, remaining);
}

// keyframes.rs:248-397
struct keyframes_constant_option keyframes_fold_true(
    const struct expr *e, struct fn_decl_ref_expr_ref_pair_option (*fns)(void *context, struct slice),
    void *context, struct slice_keyframes_constant_pair_list *env, size_t depth,
    struct keyframes_budget *remaining) {
    return keyframes_fold(true, e, fns, context, env, depth, remaining);
}

// keyframes.rs:401-408
struct fold_string keyframes_text(struct keyframes_constant c) {
    if (c.kind == KEYFRAMES_CONSTANT_STR)
        return c.str;
    if (c.kind == KEYFRAMES_CONSTANT_NUMBER)
        return (struct fold_string){FOLD_STRING_BUILT, .built = js(c.number)};
    return (struct fold_string){FOLD_STRING_BORROWED, .borrowed = c.bool_ ? TEXT("true") : TEXT("false")};
}

// One design token's contribution to a keyframe value: the folded colour of an entry that the part
// names, or the part as written. An entry that varies while the app runs has no single colour.
static bool keyframes_take(struct slice part, struct theme_entry_list theme, struct builder *out,
                           struct slice *error) {
    const struct theme_entry *found = nullptr;
    EACH (e, theme) {
        if (part.length
            && (slice_equal(e->name, part) || (e->role.some && slice_equal(e->role.value, part)))) {
            found = e;
            break;
        }
    }
    if (!found) {
        put(out, part);
        return true;
    }
    if (found->open.count) {
        *error = format("`{}` follows a dial that changes while the app runs, and a keyframe is folded once",
                        part);
        return false;
    }
    if (found->slices.count) {
        *error = format("`{}` varies by an app axis, and a keyframe is folded once", part);
        return false;
    }
    put(out, found->value);
    return true;
}

// keyframes.rs:419-457
bool keyframes_tokens(struct slice value, struct theme_entry_list theme, struct slice *out,
                      struct slice *error) {
    struct builder text = {};
    size_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < value.length;) {
        uint32_t at = i, c = next_code_point(value, &i);
        switch (c) {
        case '(':
            depth++;
            break;
        case ')':
            if (depth)
                depth--;
            break;
        default:
            if (depth == 0 && (is_whitespace(c) || c == ',')) {
                if (!keyframes_take(slice_range(value, start, at), theme, &text, error))
                    return false;
                put_code_point(&text, c);
                start = i;
            }
            break;
        }
    }
    if (!keyframes_take(slice_from(value, start), theme, &text, error))
        return false;
    *out = built(&text);
    return true;
}
