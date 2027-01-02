// contract/certify-validator/src/lib.rs; validation scratch lists use the caller's session arena.
#include "properties-cert.h"

struct cert_ctx {
    const struct property_certificate *cert;
    struct property_cert_ineq_list ineqs;
    struct property_cert_bool_list bools;
    struct property_cert_eq_list eqs, neqs;
    uint64_t steps, limit;
};

static bool cert_fail(struct slice *error, struct slice message) {
    if (error) *error = message;
    return false;
}
static bool cert_range(__int128 lo, __int128 hi) {
    return lo <= hi && lo >= PROPERTY_CERT_SAFE_INT_MIN && hi <= PROPERTY_CERT_SAFE_INT_MAX;
}
static const struct property_cert_domain *cert_domain(const struct property_certificate *c,
                                                       struct slice name) {
    EACH (d, c->domains) if (slice_equal(d->name, name)) return d;
    return nullptr;
}
static bool cert_require_fi(const struct property_certificate *c, struct slice name,
                            struct slice *error) {
    const struct property_cert_domain *d = cert_domain(c, name);
    if (!d) return cert_fail(error, format("undeclared `{}`", name));
    if (!d->finite || !d->integral)
        return cert_fail(error, format("`{}` lacks proven finiteness/integrality", name));
    return true;
}
static void cert_infer_range(const struct cert_ctx *ctx, struct slice name,
                             bool *has_lo, __int128 *lo, bool *has_hi, __int128 *hi) {
    const struct property_cert_domain *d = cert_domain(ctx->cert, name);
    *has_lo = d && d->has_bounds;
    *has_hi = d && d->has_bounds;
    if (d && d->has_bounds) { *lo=d->lo; *hi=d->hi; }
    EACH (iq, ctx->ineqs) {
        if (iq->terms.count != 1 || !slice_equal(iq->terms.at[0].name,name)) continue;
        __int128 coefficient=iq->terms.at[0].coefficient;
        if (coefficient>0) {
            __int128 bound=iq->rhs/coefficient;
            if (iq->rhs%coefficient<0) bound--;
            if (!*has_hi || bound<*hi) { *hi=bound; *has_hi=true; }
        } else if (coefficient<0) {
            __int128 numerator, denominator;
            __int128 neg_rhs;
            if (__builtin_sub_overflow((__int128)0,coefficient,&denominator)
                || __builtin_sub_overflow((__int128)0,iq->rhs,&neg_rhs)
                || __builtin_sub_overflow(neg_rhs,coefficient,&numerator)
                || __builtin_sub_overflow(numerator,1,&numerator)) continue;
            __int128 bound=numerator/denominator;
            if (numerator%denominator<0) bound--;
            if (!*has_lo || bound>*lo) { *lo=bound; *has_lo=true; }
        }
    }
}
static bool cert_eq_reachable(const struct property_cert_eq_list *eqs, struct slice start,
                              struct slice goal) {
    struct slice_list seen = {}, stack = {};
    PUSH(&seen, start); PUSH(&stack, start);
    while (stack.count) {
        struct slice cur = stack.at[--stack.count];
        if (slice_equal(cur, goal)) return true;
        EACH (e, *eqs) {
            struct slice next = {};
            if (slice_equal(e->a, cur)) next = e->b;
            else if (slice_equal(e->b, cur)) next = e->a;
            if (!next.length) continue;
            bool had = false;
            EACH (v, seen) had |= slice_equal(*v, next);
            if (!had) { PUSH(&seen, next); PUSH(&stack, next); }
        }
    }
    return false;
}
static bool cert_farkas(const struct cert_ctx *ctx, const struct property_cert_weight_list *weights,
                        struct slice *error) {
    if (!weights->count) return cert_fail(error, TEXT("empty Farkas weights"));
    bool nonzero = false;
    struct property_cert_term_list sums = {};
    __int128 rhs = 0;
    EACH (w, *weights) {
        if (!w->weight) continue;
        nonzero = true;
        if (w->premise >= ctx->ineqs.count) return cert_fail(error, TEXT("bad premise index"));
        if (w->weight > (((unsigned __int128)1 << 127) - 1))
            return cert_fail(error, TEXT("weight overflow"));
        __int128 k = (__int128)w->weight;
        const struct property_cert_ineq *iq = &ctx->ineqs.at[w->premise];
        __int128 rp;
        if (__builtin_mul_overflow(iq->rhs, k, &rp) || __builtin_add_overflow(rhs, rp, &rhs))
            return cert_fail(error, TEXT("rhs overflow"));
        EACH (t, iq->terms) {
            if (!cert_require_fi(ctx->cert, t->name, error)) return false;
            __int128 p, *sum = nullptr;
            if (__builtin_mul_overflow(t->coefficient, k, &p)) return cert_fail(error, TEXT("coeff overflow"));
            for (uint32_t i=0; i<sums.count; i++) if (slice_equal(sums.at[i].name,t->name)) { sum=&sums.at[i].coefficient; break; }
            if (!sum) { PUSH(&sums, ((struct property_cert_term){t->name, 0})); sum=&sums.at[sums.count-1].coefficient; }
            if (__builtin_add_overflow(*sum, p, sum)) return cert_fail(error, TEXT("sum overflow"));
        }
    }
    if (!nonzero) return cert_fail(error, TEXT("empty Farkas weights"));
    EACH (t, sums) if (t->coefficient) return cert_fail(error, format("Farkas failed for `{}`", t->name));
    return rhs < 0 || cert_fail(error, TEXT("Farkas failed"));
}
static bool cert_arith(const struct cert_ctx *ctx, const struct property_cert_arith *a,
                       struct slice *error) {
    if (!cert_require_fi(ctx->cert, a->lhs_var, error)) return false;
    if (a->rhs_var.some && !cert_require_fi(ctx->cert, a->rhs_var.value, error)) return false;
    bool has_lo,has_hi; __int128 lo,hi;
    cert_infer_range(ctx,a->lhs_var,&has_lo,&lo,&has_hi,&hi);
    if(has_lo&&has_hi&&lo<=hi&&(a->lhs_lo>lo||a->lhs_hi<hi))
        return cert_fail(error,format("`{}` bounds tighter than proven domain",a->lhs_var));
    if(a->rhs_var.some) {
        cert_infer_range(ctx,a->rhs_var.value,&has_lo,&lo,&has_hi,&hi);
        if(has_lo&&has_hi&&lo<=hi&&(a->rhs_lo>lo||a->rhs_hi<hi))
            return cert_fail(error,format("`{}` bounds tighter than proven domain",a->rhs_var.value));
    }
    if (!cert_range(a->lhs_lo,a->lhs_hi) || !cert_range(a->rhs_lo,a->rhs_hi) || !cert_range(a->out_lo,a->out_hi))
        return cert_fail(error, TEXT("safe-arith bounds outside binary64 safe range"));
    __int128 computed_lo=0, computed_hi=0;
    switch (a->op) {
    case PROPERTY_CERT_ADD:
        if (__builtin_add_overflow(a->lhs_lo,a->rhs_lo,&computed_lo)||__builtin_add_overflow(a->lhs_hi,a->rhs_hi,&computed_hi)) return cert_fail(error,TEXT("arithmetic overflow in safe check"));
        break;
    case PROPERTY_CERT_SUB:
        if (__builtin_sub_overflow(a->lhs_lo,a->rhs_hi,&computed_lo)||__builtin_sub_overflow(a->lhs_hi,a->rhs_lo,&computed_hi)) return cert_fail(error,TEXT("arithmetic overflow in safe check"));
        break;
    case PROPERTY_CERT_MUL_CONST: {
        __int128 x,y; if (__builtin_mul_overflow(a->lhs_lo,a->multiplier,&x)||__builtin_mul_overflow(a->lhs_hi,a->multiplier,&y)) return cert_fail(error,TEXT("arithmetic overflow in safe check"));
        computed_lo=x<y?x:y; computed_hi=x>y?x:y; break;
    }
    default: return cert_fail(error,TEXT("unknown safe-arith operation"));
    }
    if (!cert_range(computed_lo,computed_hi) || computed_lo<a->out_lo || computed_hi>a->out_hi)
        return cert_fail(error,TEXT("computed range exceeds the declared safe-arith output"));
    return true;
}
static bool cert_has_label(const struct property_cert_branch_list *branches, struct slice label) {
    EACH (b, *branches) if (slice_equal(b->label,label)) return true;
    return false;
}
static bool cert_node(struct cert_ctx *ctx, const struct property_cert_node *node, struct slice *error) {
    if (++ctx->steps > ctx->limit) return cert_fail(error,TEXT("certificate exceeded step limit"));
    switch (node->kind) {
    case PROPERTY_CERT_FARKAS: return cert_farkas(ctx,&node->farkas,error);
    case PROPERTY_CERT_EQUALITY: {
        bool neq=false; EACH(e,ctx->neqs) neq |= (slice_equal(e->a,node->equality.a)&&slice_equal(e->b,node->equality.b))||(slice_equal(e->a,node->equality.b)&&slice_equal(e->b,node->equality.a));
        const struct property_cert_domain *a=cert_domain(ctx->cert,node->equality.a),*b=cert_domain(ctx->cert,node->equality.b);
        if (!neq || (a&&!a->finite) || (b&&!b->finite)) return cert_fail(error,TEXT("invalid or non-finite equality step"));
        return cert_eq_reachable(&ctx->eqs,node->equality.a,node->equality.b)||cert_fail(error,TEXT("equality disconnected"));
    }
    case PROPERTY_CERT_BOOL_CONTRADICTION: {
        unsigned mask=0; EACH(b,ctx->bools) if(slice_equal(b->name,node->bool_contradiction)) mask |= b->value?1:2;
        return mask==3||cert_fail(error,TEXT("bool contradiction missing"));
    }
    case PROPERTY_CERT_SAFE_ARITH:
        if (!node->safe_arith.inner) return cert_fail(error,TEXT("missing safe-arith proof node"));
        EACH(a,node->safe_arith.checks) if(!cert_arith(ctx,a,error)) return false;
        return cert_node(ctx,node->safe_arith.inner,error);
    case PROPERTY_CERT_FRAME_ONLY_WRITES:
        EACH(w,node->frame.writes) { bool allowed=false; EACH(a,node->frame.allowed) allowed|=slice_equal(*w,*a); if(!allowed)return cert_fail(error,TEXT("frame write outside allowlist")); }
        return true;
    case PROPERTY_CERT_CASE_SPLIT: {
        const struct property_cert_branch_list *bs=&node->split.branches;
        if(node->split.kind==PROPERTY_CERT_SPLIT_BOOL) {
            if(bs->count!=2||!cert_has_label(bs,TEXT("true"))||!cert_has_label(bs,TEXT("false"))) return cert_fail(error,TEXT("non-exhaustive case split"));
        } else if(node->split.kind==PROPERTY_CERT_SPLIT_ENUM_TAG) {
            if(!node->split.variants.count) return cert_fail(error,TEXT("non-exhaustive case split"));
            EACH(v,node->split.variants) if(!cert_has_label(bs,*v)) return cert_fail(error,TEXT("non-exhaustive case split"));
        } else if(node->split.kind==PROPERTY_CERT_SPLIT_INT_ORDER) {
            if(bs->count!=2||!cert_has_label(bs,TEXT("lt"))||!cert_has_label(bs,TEXT("ge")))
                return cert_fail(error,TEXT("non-exhaustive case split"));
            if(!cert_require_fi(ctx->cert,node->split.left,error)||!cert_require_fi(ctx->cert,node->split.right,error)) return false;
        } else return cert_fail(error,TEXT("unknown case split"));
        EACH(branch,*bs) {
            struct cert_ctx child=*ctx;
            if(node->split.kind==PROPERTY_CERT_SPLIT_BOOL) PUSH(&child.bools,((struct property_cert_bool){node->split.left,slice_equal(branch->label,TEXT("true"))}));
            else if(node->split.kind==PROPERTY_CERT_SPLIT_ENUM_TAG) PUSH(&child.eqs,((struct property_cert_eq){node->split.left,format("tag::{}",branch->label)}));
            else {
                bool lt=slice_equal(branch->label,TEXT("lt"));
                struct property_cert_ineq iq={}; PUSH(&iq.terms,((struct property_cert_term){lt?node->split.left:node->split.right,1})); PUSH(&iq.terms,((struct property_cert_term){lt?node->split.right:node->split.left,-1})); iq.rhs=lt?-1:0; PUSH(&child.ineqs,iq);
            }
            if(!branch->proof||!cert_node(&child,branch->proof,error)) return false;
            ctx->steps=child.steps;
        }
        return true;
    }}
    return cert_fail(error,TEXT("unknown certificate node"));
}
bool properties_cert_validate(const struct property_certificate *cert, struct property_cert_validated *out, struct slice *error) {
    if(error)*error=(struct slice){};
    if(!cert||!cert->step_limit||!cert->ir_digest.length||!cert->claim_digest.length) return cert_fail(error,TEXT("invalid certificate header"));
    EACH(d,cert->domains) { if(d->has_bounds&&!cert_range(d->lo,d->hi))return cert_fail(error,format("domain `{}` outside safe range",d->name)); }
    struct cert_ctx ctx={.cert=cert,.ineqs=cert->base_ineqs,.bools=cert->base_bools,.eqs=cert->base_eqs,.neqs=cert->base_neqs,.limit=cert->step_limit};
    if(!cert_node(&ctx,&cert->root,error)) return false;
    if(out)*out=(struct property_cert_validated){cert->obligation,ctx.steps};
    return true;
}
