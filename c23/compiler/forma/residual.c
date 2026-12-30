// forma/src/residual.rs
#include "forma.h"

static void residual_each_base(const struct residual *self, void (*f)(void *context, struct slice),
                               void *context);
static struct slice residual_atom_css(const struct atom *atom);
static double residual_times_factor(void *context, double c);
static double residual_over_factor(void *context, double c);
static void residual_push_base(void *context, struct slice name);
static struct slice residual_call_css(const char *name, struct residual_list args);

// residual.rs:44-46
struct residual residual_base(struct slice name) {
    return residual_atom((struct atom){.kind = ATOM_BASE, .base = name});
}

// residual.rs:49-54
struct residual residual_px(double n) {
    return (struct residual){.terms = {}, .px = n};
}

// residual.rs:56-61
struct residual residual_atom(struct atom atom) {
    struct residual out = {};
    PUSH(&out.terms, {atom, 1.0});
    return out;
}

// residual.rs:64-66
struct f64_option residual_constant(const struct residual *self) {
    if (self->terms.count)
        return (struct f64_option){};
    return (struct f64_option){true, self->px};
}

// residual.rs:70-75
struct slice_option residual_bare(const struct residual *self) {
    if (self->terms.count == 1 && self->terms.at[0].first.kind == ATOM_BASE && self->terms.at[0].second == 1.0
        && self->px == 0.0)
        return (struct slice_option){true, self->terms.at[0].first.base};
    return (struct slice_option){};
}

// residual.rs:78-84
struct residual residual_plus(struct residual self, struct residual other, double sign) {
    EACH (term, other.terms)
        residual_add(&self, term->first, sign * term->second);
    self.px += sign * other.px;
    return self;
}

// residual.rs:86-92
void residual_add(struct residual *self, struct atom atom, double c) {
    struct atom_f64_pair *term = nullptr;
    EACH (t, self->terms) {
        if (atom_equal(&t->first, &atom)) {
            term = t;
            break;
        }
    }
    if (term)
        term->second += c;
    else
        PUSH(&self->terms, {atom, c});
    RETAIN(kept, &self->terms, kept->second != 0.0);
}

// residual.rs:96-98
struct residual residual_times(struct residual self, double n) {
    return residual_scaled(self, residual_times_factor, &n);
}

static double residual_times_factor(void *context, double c) {
    return c * *(const double *)context;
}

// residual.rs:101-103
struct residual residual_over(struct residual self, double n) {
    return residual_scaled(self, residual_over_factor, &n);
}

static double residual_over_factor(void *context, double c) {
    return c / *(const double *)context;
}

// residual.rs:105-112
struct residual residual_scaled(struct residual self, double (*f)(void *context, double), void *context) {
    EACH (term, self.terms)
        term->second = f(context, term->second);
    RETAIN(kept, &self.terms, kept->second != 0.0);
    self.px = f(context, self.px);
    return self;
}

// residual.rs:116-137
struct residual residual_pick(struct residual_list args, bool max) {
    bool has_constant = false;
    double constant = 0;
    struct residual_list rest = {};
    EACH (a, args) {
        struct f64_option n = residual_constant(a);
        if (n.some) {
            if (!has_constant)
                constant = n.value;
            else
                constant = max ? fmax(constant, n.value) : fmin(constant, n.value);
            has_constant = true;
        } else {
            bool seen = false;
            EACH (r, rest)
                seen |= residual_equal(r, a);
            if (!seen)
                PUSH(&rest, *a);
        }
    }
    if (has_constant)
        PUSH(&rest, residual_px(constant));
    if (rest.count == 1)
        return *POP(&rest);
    if (max)
        return residual_atom((struct atom){.kind = ATOM_MAX, .max = rest});
    return residual_atom((struct atom){.kind = ATOM_MIN, .min = rest});
}

// residual.rs:140-142
struct residual residual_clamp(struct residual low, struct residual middle, struct residual high) {
    struct residual_x3 *bounds = BOX((struct residual_x3){.at = {low, middle, high}});
    return residual_atom((struct atom){.kind = ATOM_CLAMP, .clamp = bounds});
}

// residual.rs:146-157
size_t residual_atoms(const struct residual *self) {
    size_t total = 0;
    EACH (term, self->terms) {
        const struct atom *atom = &term->first;
        total++;
        if (atom->kind == ATOM_CLAMP) {
            for (size_t i = 0; i < 3; i++)
                total += residual_atoms(&atom->clamp->at[i]);
        } else if (atom->kind != ATOM_BASE) {
            struct residual_list args = atom->kind == ATOM_MIN ? atom->min : atom->max;
            EACH (arg, args)
                total += residual_atoms(arg);
        }
    }
    return total;
}

// residual.rs:160-170
bool residual_finite(const struct residual *self) {
    if (!isfinite(self->px))
        return false;
    EACH (term, self->terms) {
        const struct atom *atom = &term->first;
        if (!isfinite(term->second))
            return false;
        if (atom->kind == ATOM_CLAMP) {
            for (size_t i = 0; i < 3; i++)
                if (!residual_finite(&atom->clamp->at[i]))
                    return false;
        } else if (atom->kind != ATOM_BASE) {
            struct residual_list args = atom->kind == ATOM_MIN ? atom->min : atom->max;
            EACH (arg, args)
                if (!residual_finite(arg))
                    return false;
        }
    }
    return true;
}

// residual.rs:173-181
struct slice_list residual_bases(const struct residual *self) {
    struct slice_list out = {};
    residual_each_base(self, residual_push_base, &out);
    return out;
}

static void residual_push_base(void *context, struct slice name) {
    struct slice_list *out = context;
    if (!slice_list_has(*out, name))
        PUSH(out, name);
}

// residual.rs:183-191
static void residual_each_base(const struct residual *self, void (*f)(void *context, struct slice),
                               void *context) {
    EACH (term, self->terms) {
        const struct atom *atom = &term->first;
        if (atom->kind == ATOM_BASE) {
            f(context, atom->base);
        } else if (atom->kind == ATOM_CLAMP) {
            for (size_t i = 0; i < 3; i++)
                residual_each_base(&atom->clamp->at[i], f, context);
        } else {
            struct residual_list args = atom->kind == ATOM_MIN ? atom->min : atom->max;
            EACH (arg, args)
                residual_each_base(arg, f, context);
        }
    }
}

// residual.rs:237-242
struct slice residual_css(const struct residual *self) {
    if (self->terms.count == 1 && self->terms.at[0].second == 1.0 && self->px == 0.0)
        return residual_atom_css(&self->terms.at[0].first);
    return format("calc({})", residual_sum(self));
}

// residual.rs:246-272
struct slice residual_sum(const struct residual *self) {
    struct builder out = {};
    for (uint32_t i = 0; i < self->terms.count; i++) {
        const struct atom_f64_pair *term = &self->terms.at[i];
        struct slice text = residual_atom_css(&term->first);
        double c = term->second;
        if (i == 0) {
            put(&out, text);
            if (c != 1.0)
                put_format(&out, " * {}", measure_num(c));
            continue;
        }
        put(&out, c < 0.0 ? TEXT(" - ") : TEXT(" + "));
        put(&out, text);
        if (fabs(c) != 1.0)
            put_format(&out, " * {}", measure_num(fabs(c)));
    }
    double n = self->px;
    if (self->terms.count == 0)
        put_format(&out, "{}px", measure_num(n));
    else if (n < 0.0)
        put_format(&out, " - {}px", measure_num(-n));
    else if (n > 0.0)
        put_format(&out, " + {}px", measure_num(n));
    return built(&out);
}

// residual.rs:284-295
static struct slice residual_atom_css(const struct atom *atom) {
    switch (atom->kind) {
    case ATOM_BASE:
        return atom->base;
    case ATOM_MIN:
        return residual_call_css("min", atom->min);
    case ATOM_MAX:
        return residual_call_css("max", atom->max);
    case ATOM_CLAMP:
        return residual_call_css("clamp", (struct residual_list){atom->clamp->at, 3, 3});
    }
    UNREACHABLE("every atom kind is listed");
}

// The text of a math function over `args`, each written as a sum.
static struct slice residual_call_css(const char *name, struct residual_list args) {
    struct slice_list parts = {};
    EACH (arg, args)
        PUSH(&parts, residual_sum(arg));
    return format("{}({})", name, slice_join(parts, TEXT(", ")));
}
