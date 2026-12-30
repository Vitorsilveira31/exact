// contract/types/src/list_maximum.rs
#include "types.h"

static bool list_maximum_bounded(const struct type_expr *ty) {
    if (ty->kind == TYPE_EXPR_BOUNDED_LIST)
        return true;
    if (ty->kind == TYPE_EXPR_LIST)
        return list_maximum_bounded(ty->list.item);
    if (ty->kind == TYPE_EXPR_OPTION)
        return list_maximum_bounded(ty->option.item);
    return false;
}

static bool list_maximum_param(const struct syntax_ast_param *param) {
    return param->ty.some && list_maximum_bounded(&param->ty.value);
}

static bool list_maximum_params(struct syntax_ast_param_list params) {
    EACH (param, params)
        if (list_maximum_param(param))
            return true;
    return false;
}

// list_maximum.rs:6-46
bool list_maximum_declared_in(const struct ast_file *file) {
    EACH (shape, file->shapes)
        EACH (field, shape->fields)
            if (list_maximum_bounded(&field->ty))
                return true;
    EACH (e, file->enums)
        EACH (variant, e->variants)
            EACH (field, variant->fields)
                if (list_maximum_bounded(&field->ty))
                    return true;
    EACH (f, file->fns)
        if (list_maximum_bounded(&f->ret) || list_maximum_params(f->params))
            return true;
    EACH (s, file->sources)
        if (list_maximum_bounded(&s->shape) || list_maximum_params(s->params))
            return true;
    EACH (c, file->components) {
        if (list_maximum_params(c->props) || list_maximum_params(c->injects))
            return true;
        EACH (action, c->actions)
            if (list_maximum_params(action->params))
                return true;
        EACH (r, c->resources)
            if (r->pages.some || list_maximum_bounded(&r->shape))
                return true;
        EACH (m, c->mutations)
            if (list_maximum_bounded(&m->shape))
                return true;
        EACH (state, c->states)
            if (state->expr.kind == EXPR_TYPED && list_maximum_bounded(&state->expr.typed.type))
                return true;
    }
    return false;
}

static bool list_maximum_is_fn(const struct types_shapes *shapes, struct slice name) {
    return slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name);
}

// list_maximum.rs:48-59
struct u32_option list_maximum_range_maximum(const struct expr *count, const struct types_scope *scope,
                                             const struct types_shapes *shapes) {
    if (count->kind != EXPR_CALL)
        return list_maximum_literal(count);
    const struct slice name = count->call.name;
    const struct expr_list args = count->call.args;
    if (list_maximum_is_fn(shapes, name))
        return list_maximum_literal(count);
    if (slice_is(name, "min")) {
        struct u32_option least = {};
        EACH (arg, args) {
            struct u32_option value = list_maximum_literal(arg);
            if (value.some && (!least.some || value.value < least.value))
                least = value;
        }
        return least;
    }
    if (slice_is(name, "length") && args.count == 1) {
        struct types_ty list = {};
        struct type_error error = {};
        if (!inference_infer(&args.at[0], scope, shapes, &list, &error))
            return (struct u32_option){};
        return types_ty_list_maximum(&list);
    }
    return (struct u32_option){};
}

// list_maximum.rs:68-73
struct list_maximum_length list_maximum_length_exact(uint32_t n) {
    return (struct list_maximum_length){.min = n, .max = {true, n}};
}

// list_maximum.rs:75-80
struct list_maximum_length list_maximum_length_sum(struct list_maximum_length self,
                                                   struct list_maximum_length other) {
    struct list_maximum_length sum = {};
    sum.min = self.min > UINT32_MAX - other.min ? UINT32_MAX : self.min + other.min;
    if (self.max.some && other.max.some && self.max.value <= UINT32_MAX - other.max.value)
        sum.max = (struct u32_option){true, self.max.value + other.max.value};
    return sum;
}

// list_maximum.rs:83-90
struct u32_option list_maximum_literal(const struct expr *e) {
    if (e->kind == EXPR_NUMBER) {
        double n = e->number.value;
        if (isfinite(n) && n == trunc(n) && n >= 0.0 && n <= (double)UINT32_MAX)
            return (struct u32_option){true, (uint32_t)n};
    }
    return (struct u32_option){};
}

// An integer literal, negated or not, as the Rust `fract() == 0.0` test admits it.
static struct f64_option list_maximum_whole(const struct expr *e) {
    struct f64_option n = expr_numeric_literal(e);
    if (n.some && isfinite(n.value) && n.value == trunc(n.value))
        return n;
    return (struct f64_option){};
}

// list_maximum.rs:93-108
struct u32_option list_maximum_slice_maximum(struct expr_list args) {
    if (args.count < 2)
        return (struct u32_option){};
    struct f64_option start = list_maximum_whole(&args.at[1]);
    if (!start.some)
        return (struct u32_option){};
    double most = 0.0;
    if (args.count < 3) {
        if (start.value >= 0.0)
            return (struct u32_option){};
        most = -start.value;
    } else {
        struct f64_option end = list_maximum_whole(&args.at[2]);
        if (!end.some)
            return (struct u32_option){};
        if ((start.value < 0.0) == (end.value < 0.0))
            most = end.value - start.value;
        else if (start.value < 0.0)
            most = fmin(end.value, -start.value);
        else
            return (struct u32_option){};
    }
    if (most <= (double)UINT32_MAX)
        return (struct u32_option){true, (uint32_t)fmax(most, 0.0)};
    return (struct u32_option){};
}

// The length of a list of `count` items, from `start` to `end` (both literal), capped at the
// items the slice keeps.
static uint32_t list_maximum_cap(uint32_t n, uint32_t start, uint32_t end) {
    uint32_t kept = n < end ? n : end;
    return kept > start ? kept - start : 0;
}

// The maximum of a list when the expression does not give one: a declared type, or for a name or
// a field, its inferred type.
static struct u32_option list_maximum_declared(const struct expr *expr, const struct types_ty *have,
                                               const struct types_scope *scope,
                                               const struct types_shapes *shapes) {
    if (have) {
        struct u32_option maximum = types_ty_list_maximum(have);
        if (maximum.some)
            return maximum;
    }
    if (expr->kind != EXPR_IDENT && expr->kind != EXPR_MEMBER)
        return (struct u32_option){};
    struct types_ty list = {};
    struct type_error error = {};
    if (!inference_infer(expr, scope, shapes, &list, &error))
        return (struct u32_option){};
    return types_ty_list_maximum(&list);
}

// list_maximum.rs:110-174
struct list_maximum_length list_maximum_length(const struct expr *expr, const struct types_ty *have,
                                               const struct types_scope *scope,
                                               const struct types_shapes *shapes) {
    if (expr->kind == EXPR_LIST)
        return list_maximum_length_exact(expr->list.items.count);
    if (expr->kind == EXPR_CALL && !list_maximum_is_fn(shapes, expr->call.name)) {
        const struct slice name = expr->call.name;
        const struct expr_list args = expr->call.args;
        if (slice_is(name, "concat") && args.count == 2) {
            struct list_maximum_length first = list_maximum_length(&args.at[0], NULL, scope, shapes);
            struct list_maximum_length second = list_maximum_length(&args.at[1], NULL, scope, shapes);
            return list_maximum_length_sum(first, second);
        }
        if (slice_is(name, "map") && args.count == 2)
            return list_maximum_length(&args.at[0], NULL, scope, shapes);
        if (slice_is(name, "sortBy") && args.count >= 1)
            return list_maximum_length(&args.at[0], have, scope, shapes);
        if (slice_is(name, "filter") && args.count == 2)
            return (struct list_maximum_length){
                .min = 0,
                .max = list_maximum_length(&args.at[0], NULL, scope, shapes).max,
            };
        if (slice_is(name, "flat") && args.count == 1 && args.at[0].kind == EXPR_LIST) {
            struct list_maximum_length sum = list_maximum_length_exact(0);
            EACH (x, args.at[0].list.items)
                sum = list_maximum_length_sum(sum, list_maximum_length(x, NULL, scope, shapes));
            return sum;
        }
        if (slice_is(name, "range") && args.count == 1) {
            struct u32_option count = list_maximum_literal(&args.at[0]);
            if (count.some)
                return list_maximum_length_exact(count.value);
            return (struct list_maximum_length){
                .min = 0,
                .max = list_maximum_range_maximum(&args.at[0], scope, shapes),
            };
        }
        if (slice_is(name, "slice") && args.count == 3 && list_maximum_literal(&args.at[1]).some
            && list_maximum_literal(&args.at[2]).some) {
            struct list_maximum_length list = list_maximum_length(&args.at[0], NULL, scope, shapes);
            uint32_t start = list_maximum_literal(&args.at[1]).value;
            uint32_t end = list_maximum_literal(&args.at[2]).value;
            return (struct list_maximum_length){
                .min = list_maximum_cap(list.min, start, end),
                .max = {true, list.max.some ? list_maximum_cap(list.max.value, start, end)
                                            : list_maximum_slice_maximum(args).value},
            };
        }
        if (slice_is(name, "slice") && args.count >= 1) {
            struct u32_option most = list_maximum_length(&args.at[0], NULL, scope, shapes).max;
            struct u32_option cut = list_maximum_slice_maximum(args);
            if (cut.some && (!most.some || cut.value < most.value))
                most = cut;
            return (struct list_maximum_length){.min = 0, .max = most};
        }
    }
    return (struct list_maximum_length){
        .min = 0,
        .max = list_maximum_declared(expr, have, scope, shapes),
    };
}

// list_maximum.rs:176-198
bool list_maximum_fits(uint32_t maximum, const struct expr *expr, const struct types_ty *have,
                       const struct types_scope *scope, const struct types_shapes *shapes, bool writer) {
    struct list_maximum_length len = list_maximum_length(expr, have, scope, shapes);
    // The type supplies the bound that the expression does not, as `keep(xs).filter(f)` does.
    // A nested call may lack a saved type.
    struct u32_option bound = len.max;
    if (!bound.some) {
        if (have) {
            bound = types_ty_list_maximum(have);
        } else {
            struct types_ty list = {};
            struct type_error error = {};
            if (inference_infer(expr, scope, shapes, &list, &error))
                bound = types_ty_list_maximum(&list);
        }
    }
    if (bound.some && bound.value <= maximum)
        return true;
    return writer && len.min <= maximum && expr->kind == EXPR_CALL
           && !list_maximum_is_fn(shapes, expr->call.name)
           && slice_in(expr->call.name, "concat", "slice", "map", "filter", "flat", "range", "split",
                       "graphemes", "sortBy");
}

// list_maximum.rs:202-207
struct u32_option types_ty_list_maximum(const struct types_ty *self) {
    if (self->kind == TYPES_TY_BOUNDED_LIST)
        return (struct u32_option){true, self->bounded_list.maximum};
    return (struct u32_option){};
}

// list_maximum.rs:210-221
bool types_ty_contains_list_maximum(const struct types_ty *self) {
    if (self->kind == TYPES_TY_BOUNDED_LIST)
        return true;
    if (self->kind == TYPES_TY_LIST)
        return types_ty_contains_list_maximum(self->list);
    if (self->kind == TYPES_TY_OPTION)
        return types_ty_contains_list_maximum(self->option);
    if (self->kind == TYPES_TY_ACTION && self->action.some) {
        EACH (param, self->action.value)
            if (types_ty_contains_list_maximum(param))
                return true;
    }
    return false;
}
