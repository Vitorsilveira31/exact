// contract/syntax/src/class.rs
#include "syntax.h"

// class.rs:6-7
enum : size_t { MAX_CLASS_LEAVES = 16 };

static void class_for_each_leaf(const struct expr *expr, void (*f)(void *context, const struct expr *),
                                void *context);
static struct const_scalar_option class_eval_const_scalar_in(const struct expr *expr,
                                                             struct slice_const_scalar_pair_list env);
static struct bool_option class_eval_const_bool_in(const struct expr *expr,
                                                   struct slice_const_scalar_pair_list env);
static struct bool_option class_binary_bool(const struct expr *expr, struct slice_const_scalar_pair_list env);

// class.rs:20-24
struct syntax_span class_error_span(struct class_error self) {
    return self.kind == CLASS_ERROR_INVALID ? self.invalid : self.too_many_leaves.span;
}

// class.rs:27-34
struct slice class_error_message(struct class_error self) {
    if (self.kind == CLASS_ERROR_INVALID)
        return TEXT("Write a style name, `none`, or a choice such as `class=(cond ? A : other ? B : none)`. "
                    "A style with parameters goes in `style`, as in `style=[Chip(active)]`");
    return format("`class=` has {} arms. Use at most {}, including `none`", self.too_many_leaves.count,
                  MAX_CLASS_LEAVES);
}

// class.rs:37-44
static void class_for_each_leaf(const struct expr *expr, void (*f)(void *context, const struct expr *),
                                void *context) {
    if (expr->kind == EXPR_TERNARY) {
        class_for_each_leaf(expr->ternary.yes, f, context);
        class_for_each_leaf(expr->ternary.no, f, context);
    } else {
        f(context, expr);
    }
}

// The leaves of a `class=` choice seen by `class_validate`: how many, and the first invalid one.
struct class_validation {
    size_t count;
    bool invalid_found;
    struct class_error invalid;
};

static void class_validate_leaf(void *context, const struct expr *leaf) {
    struct class_validation *v = context;
    v->count++;
    if (leaf->kind != EXPR_IDENT && leaf->kind != EXPR_NONE && !v->invalid_found) {
        v->invalid_found = true;
        v->invalid = (struct class_error){CLASS_ERROR_INVALID, .invalid = expr_span(leaf)};
    }
}

// class.rs:47-63
bool class_validate(const struct expr *expr, struct class_error *error) {
    struct class_validation v = {};
    class_for_each_leaf(expr, class_validate_leaf, &v);
    if (v.invalid_found) {
        *error = v.invalid;
        return false;
    }
    if (v.count > MAX_CLASS_LEAVES) {
        *error =
            (struct class_error){CLASS_ERROR_TOO_MANY_LEAVES, .too_many_leaves = {v.count, expr_span(expr)}};
        return false;
    }
    return true;
}

static void class_add_alternative(void *context, const struct expr *leaf) {
    struct slice_option_list *names = context;
    struct slice_option name = {};
    if (leaf->kind == EXPR_IDENT)
        name = (struct slice_option){true, leaf->ident.name};
    bool seen = false;
    EACH (other, *names)
        if (slice_option_equal(*other, name)) {
            seen = true;
            break;
        }
    if (!seen)
        PUSH(names, name);
}

// class.rs:67-80
bool class_alternatives(const struct expr *expr, struct slice_option_list *out, struct class_error *error) {
    TRY(class_validate(expr, error));
    struct slice_option_list names = {};
    class_for_each_leaf(expr, class_add_alternative, &names);
    *out = names;
    return true;
}

static void class_add_style_name(void *context, const struct expr *leaf) {
    struct slice_syntax_span_pair_list *names = context;
    if (leaf->kind == EXPR_IDENT)
        PUSH(names, {leaf->ident.name, leaf->ident.span});
}

// class.rs:83-91
struct slice_syntax_span_pair_list class_style_names(const struct expr *expr) {
    struct slice_syntax_span_pair_list names = {};
    class_for_each_leaf(expr, class_add_style_name, &names);
    return names;
}

// class.rs:94-100
void class_for_each_cond(const struct expr *expr, void (*f)(void *context, const struct expr *),
                         void *context) {
    if (expr->kind == EXPR_TERNARY) {
        f(context, expr->ternary.condition);
        class_for_each_cond(expr->ternary.yes, f, context);
        class_for_each_cond(expr->ternary.no, f, context);
    }
}

// class.rs:104-114
struct expr class_map_conds(const struct expr *expr, struct expr (*f)(void *context, const struct expr *),
                            void *context) {
    if (expr->kind != EXPR_TERNARY)
        return expr_clone(expr);
    struct expr cond = f(context, expr->ternary.condition);
    struct expr yes = class_map_conds(expr->ternary.yes, f, context);
    struct expr no = class_map_conds(expr->ternary.no, f, context);
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(cond), BOX(yes), BOX(no), expr->ternary.span}};
}

// class.rs:117-133
struct expr class_fold_expr(const struct expr *expr) {
    if (expr->kind != EXPR_TERNARY)
        return expr_clone(expr);
    struct bool_option b = class_eval_const_bool(expr->ternary.condition);
    if (b.some)
        return class_fold_expr(b.value ? expr->ternary.yes : expr->ternary.no);
    struct expr cond = expr_clone(expr->ternary.condition);
    struct expr yes = class_fold_expr(expr->ternary.yes);
    struct expr no = class_fold_expr(expr->ternary.no);
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(cond), BOX(yes), BOX(no), expr->ternary.span}};
}

static struct const_scalar_option class_scalar(struct const_scalar value) {
    return (struct const_scalar_option){true, value};
}

// class.rs:144-191
static struct const_scalar_option class_eval_const_scalar_in(const struct expr *expr,
                                                             struct slice_const_scalar_pair_list env) {
    switch (expr->kind) {
    case EXPR_TYPED:
        return class_eval_const_scalar_in(expr->typed.value, env);
    case EXPR_IDENT:
        EACH_BACK (entry, env)
            if (slice_equal(entry->first, expr->ident.name))
                return (struct const_scalar_option){true, const_scalar_clone(&entry->second)};
        return (struct const_scalar_option){};
    case EXPR_BOOL:
        return class_scalar((struct const_scalar){CONST_SCALAR_BOOL, .bool_ = expr->bool_.value});
    case EXPR_NUMBER:
        if (!isfinite(expr->number.value))
            return (struct const_scalar_option){};
        return class_scalar((struct const_scalar){CONST_SCALAR_NUMBER, .number = expr->number.value});
    case EXPR_STR:
        return class_scalar((struct const_scalar){CONST_SCALAR_STR, .str = expr->str.text});
    case EXPR_TEMPLATE: {
        struct builder text = {};
        EACH (part, expr->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR)
                return (struct const_scalar_option){};
            put(&text, part->text);
        }
        return class_scalar((struct const_scalar){CONST_SCALAR_STR, .str = built(&text)});
    }
    case EXPR_NONE:
        return class_scalar((struct const_scalar){CONST_SCALAR_NONE});
    case EXPR_SOME: {
        struct const_scalar_option inner = class_eval_const_scalar_in(expr->some.value, env);
        if (!inner.some)
            return (struct const_scalar_option){};
        return class_scalar((struct const_scalar){CONST_SCALAR_SOME, .some = BOX(inner.value)});
    }
    case EXPR_UNARY:
        if (expr->unary.op == UN_OP_NEG) {
            struct const_scalar_option inner = class_eval_const_scalar_in(expr->unary.operand, env);
            if (!inner.some || inner.value.kind != CONST_SCALAR_NUMBER)
                return (struct const_scalar_option){};
            return class_scalar((struct const_scalar){CONST_SCALAR_NUMBER, .number = -inner.value.number});
        } else {
            struct bool_option inner = class_eval_const_bool_in(expr->unary.operand, env);
            if (!inner.some)
                return (struct const_scalar_option){};
            return class_scalar((struct const_scalar){CONST_SCALAR_BOOL, .bool_ = !inner.value});
        }
    case EXPR_TERNARY: {
        struct bool_option b = class_eval_const_bool_in(expr->ternary.condition, env);
        if (!b.some)
            return (struct const_scalar_option){};
        return class_eval_const_scalar_in(b.value ? expr->ternary.yes : expr->ternary.no, env);
    }
    case EXPR_LET: {
        struct const_scalar_option bound = class_eval_const_scalar_in(expr->let.value, env);
        if (!bound.some)
            return (struct const_scalar_option){};
        struct slice_const_scalar_pair_list next = COPY(env);
        PUSH(&next, {expr->let.name, bound.value});
        return class_eval_const_scalar_in(expr->let.body, next);
    }
    case EXPR_BINARY: {
        struct bool_option b = class_binary_bool(expr, env);
        if (!b.some)
            return (struct const_scalar_option){};
        return class_scalar((struct const_scalar){CONST_SCALAR_BOOL, .bool_ = b.value});
    }
    default:
        return (struct const_scalar_option){};
    }
}

// class.rs:194-196
struct bool_option class_eval_const_bool(const struct expr *expr) {
    return class_eval_const_bool_in(expr, (struct slice_const_scalar_pair_list){});
}

// class.rs:198-203
static struct bool_option class_eval_const_bool_in(const struct expr *expr,
                                                   struct slice_const_scalar_pair_list env) {
    struct const_scalar_option value = class_eval_const_scalar_in(expr, env);
    if (value.some && value.value.kind == CONST_SCALAR_BOOL)
        return (struct bool_option){true, value.value.bool_};
    return (struct bool_option){};
}

// class.rs:205-246
static struct bool_option class_binary_bool(const struct expr *expr,
                                            struct slice_const_scalar_pair_list env) {
    const struct expr *lhs = expr->binary.left;
    const struct expr *rhs = expr->binary.right;
    switch (expr->binary.op) {
    case BIN_OP_AND: {
        struct bool_option left = class_eval_const_bool_in(lhs, env);
        if (!left.some)
            return (struct bool_option){};
        if (!left.value)
            return (struct bool_option){true, false};
        return class_eval_const_bool_in(rhs, env);
    }
    case BIN_OP_OR: {
        struct bool_option left = class_eval_const_bool_in(lhs, env);
        if (!left.some)
            return (struct bool_option){};
        if (left.value)
            return (struct bool_option){true, true};
        return class_eval_const_bool_in(rhs, env);
    }
    case BIN_OP_EQ:
    case BIN_OP_NE: {
        struct const_scalar_option a = class_eval_const_scalar_in(lhs, env);
        if (!a.some)
            return (struct bool_option){};
        struct const_scalar_option b = class_eval_const_scalar_in(rhs, env);
        if (!b.some)
            return (struct bool_option){};
        // The type checker refuses a comparison of a number with a text.
        bool none = a.value.kind == CONST_SCALAR_NONE || b.value.kind == CONST_SCALAR_NONE;
        if (!none && a.value.kind != b.value.kind)
            return (struct bool_option){};
        bool equal = const_scalar_equal(&a.value, &b.value);
        return (struct bool_option){true, equal == (expr->binary.op == BIN_OP_EQ)};
    }
    case BIN_OP_LT:
    case BIN_OP_LE:
    case BIN_OP_GT:
    case BIN_OP_GE: {
        struct const_scalar_option a = class_eval_const_scalar_in(lhs, env);
        if (!a.some)
            return (struct bool_option){};
        struct const_scalar_option b = class_eval_const_scalar_in(rhs, env);
        if (!b.some)
            return (struct bool_option){};
        if (a.value.kind != CONST_SCALAR_NUMBER || b.value.kind != CONST_SCALAR_NUMBER)
            return (struct bool_option){};
        double x = a.value.number, y = b.value.number;
        switch (expr->binary.op) {
        case BIN_OP_LT:
            return (struct bool_option){true, x < y};
        case BIN_OP_LE:
            return (struct bool_option){true, x <= y};
        case BIN_OP_GT:
            return (struct bool_option){true, x > y};
        default:
            return (struct bool_option){true, x >= y};
        }
    }
    default:
        return (struct bool_option){};
    }
}
