// forma/src/bound.rs
#include "forma.h"

// bound.rs:26-33
bool bound_walk_enter(struct bound_walk *self, size_t i) {
    if (self->depth >= MAX_REFERENCE_DEPTH) {
        if (!self->deep.some)
            self->deep = (struct size_option){true, i};
        return false;
    }
    self->depth += 1;
    return true;
}

// bound.rs:57-144
static void bound_said(struct forma_diagnostic_list *out, struct slice_slice_pair_option over, uint32_t line,
                       uint32_t col) {
    if (over.some)
        PUSH(out, forma_diagnostic_new(over.value.first, over.value.second, line, col));
}

static struct slice_slice_pair_option bound_meta_over(struct slice k, struct slice v) {
    return css_over_bytes(TEXT("a metadata word"), format("{}={}", k, v));
}

static void bound_preflight_token(struct forma_diagnostic_list *out, const struct syntax_token *t) {
    bound_said(out, css_over_bytes(TEXT("a name"), t->name.value), t->name.line, t->name.col);
    if (t->kind.some)
        bound_said(out, css_over_bytes(TEXT("a kind"), t->kind.value), t->name.line, t->name.col);
    bound_said(out, css_over_limit(t->value.value), t->value.line, t->value.col);
    EACH (w, t->whens) {
        bound_said(out, css_over_limit(w->value.value), w->value.line, w->value.col);
        EACH (cond, w->conds) {
            bound_said(out, css_over_bytes(TEXT("a name"), cond->first), w->value.line, w->value.col);
            bound_said(out, css_over_bytes(TEXT("a name"), cond->second), w->value.line, w->value.col);
        }
    }
    EACH (kv, t->meta)
        bound_said(out, bound_meta_over(kv->first, kv->second), t->value.line, t->value.col);
}

struct forma_diagnostic_list bound_preflight(const struct design *design) {
    struct forma_diagnostic_list out = {};
    bound_said(&out, css_over_bytes(TEXT("a name"), design->name), 1, 1);
    EACH (t, design->tokens)
        bound_preflight_token(&out, t);
    EACH (t, design->icons)
        bound_preflight_token(&out, t);
    EACH (t, design->params)
        bound_preflight_token(&out, t);
    EACH (d, design->dials) {
        bound_said(&out, css_over_bytes(TEXT("a name"), d->name.value), d->name.line, d->name.col);
        bound_said(&out, css_over_limit(d->value.value), d->value.line, d->value.col);
        if (d->range.some) {
            bound_said(&out, css_over_limit(d->range.value.first), d->value.line, d->value.col);
            bound_said(&out, css_over_limit(d->range.value.second), d->value.line, d->value.col);
        }
        EACH (kv, d->meta)
            bound_said(&out, bound_meta_over(kv->first, kv->second), d->value.line, d->value.col);
    }
    EACH (c, design->components) {
        bound_said(&out, css_over_bytes(TEXT("a name"), c->name.value), c->name.line, c->name.col);
        EACH (p, c->params) {
            bound_said(&out, css_over_bytes(TEXT("a name"), p->name.value), p->name.line, p->name.col);
            bound_said(&out, css_over_bytes(TEXT("a kind"), p->kind), p->name.line, p->name.col);
            bound_said(&out, css_over_limit(p->value.value), p->value.line, p->value.col);
            if (p->range.some) {
                bound_said(&out, css_over_limit(p->range.value.first), p->value.line, p->value.col);
                bound_said(&out, css_over_limit(p->range.value.second), p->value.line, p->value.col);
            }
            EACH (kv, p->meta)
                bound_said(&out, bound_meta_over(kv->first, kv->second), p->value.line, p->value.col);
        }
    }
    // How many axes, and how many `when` lines a token, before anything walks them: every
    // pass over a token's lines or a tuple's modes is linear in these.
    if (BOUND_MAX_AXES < design->axes.count) {
        const struct forma_syntax_axis *a = &design->axes.at[BOUND_MAX_AXES];
        struct slice why =
            format("a design has at most {} axes; this one has {}", BOUND_MAX_AXES, design->axes.count);
        bound_said(&out, (struct slice_slice_pair_option){true, {TEXT("forma-axes"), why}}, a->name.line,
                   a->name.col);
    }
    for (int pass = 0; pass < 2; pass++) {
        const struct syntax_token_list *tokens = pass == 0 ? &design->tokens : &design->params;
        EACH (t, *tokens) {
            if (MAX_WHENS < t->whens.count) {
                const struct when *w = &t->whens.at[MAX_WHENS];
                struct slice why = format("a token or param has at most {} `when` lines; this one has {}",
                                          MAX_WHENS, t->whens.count);
                bound_said(&out, (struct slice_slice_pair_option){true, {TEXT("forma-whens"), why}}, w->line,
                           w->col);
            }
        }
    }
    EACH (a, design->axes) {
        bound_said(&out, css_over_bytes(TEXT("a name"), a->name.value), a->name.line, a->name.col);
        EACH (v, a->values)
            bound_said(&out, css_over_bytes(TEXT("a name"), *v), a->name.line, a->name.col);
    }
    if (design->exports.some)
        EACH (e, design->exports.value)
            bound_said(&out, css_over_bytes(TEXT("a name"), e->value), e->line, e->col);
    return out;
}

// bound.rs:148-153
struct slice_slice_pair bound_too_deep(void) {
    return (struct slice_slice_pair){
        TEXT("forma-reference-depth"),
        format(
            "a chain of tokens naming one another, with the functions their values nest, is at most {} deep",
            MAX_REFERENCE_DEPTH),
    };
}

// bound.rs:155-160
// The folds on this thread's stack now: each token followed (`Checker::value`) and each
// function folded (`measure::func`, `fold::func`), which compose (512 tokens each
// nesting 32 functions inside both bounds overflowed a 2 MB stack).
thread_local size_t BOUND_DEPTH;

// bound.rs:167-169
void deeper_drop(struct deeper *self) {
    (void)self;
    BOUND_DEPTH = BOUND_DEPTH > 0 ? BOUND_DEPTH - 1 : 0;
}

// bound.rs:173-180
struct deeper_option bound_deeper(void) {
    if (BOUND_DEPTH >= MAX_REFERENCE_DEPTH)
        return (struct deeper_option){};
    BOUND_DEPTH += 1;
    return (struct deeper_option){true, {}};
}
