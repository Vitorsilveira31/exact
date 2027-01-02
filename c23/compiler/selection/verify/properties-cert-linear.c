// contract/certify/src/farkas.rs; caller owns all values in its session arena.
#include "properties-cert-linear.h"

static unsigned __int128 linear_gcd(unsigned __int128 a, unsigned __int128 b) {
    while (b) { unsigned __int128 r = a % b; a = b; b = r; }
    return a ? a : 1;
}
static unsigned __int128 linear_abs(__int128 value) {
    return value < 0 ? (unsigned __int128)(-(value + 1)) + 1 : (unsigned __int128)value;
}
static bool linear_take(struct property_cert_linear_budget *b) {
    if (!b->remaining) return false;
    b->remaining--;
    return true;
}
static bool linear_add_term(struct property_cert_term_list *terms, struct slice name,
                            __int128 delta) {
    for (uint32_t i = 0; i < terms->count; i++) {
        if (!slice_equal(terms->at[i].name, name)) continue;
        if (__builtin_add_overflow(terms->at[i].coefficient, delta,
                                   &terms->at[i].coefficient)) return false;
        return true;
    }
    PUSH(terms, ((struct property_cert_term){name, delta}));
    return true;
}
static bool linear_add_weight(struct property_cert_weight_list *weights, uint32_t premise,
                              unsigned __int128 delta) {
    for (uint32_t i = 0; i < weights->count; i++) {
        if (weights->at[i].premise != premise) continue;
        unsigned __int128 sum;
        if (__builtin_add_overflow(weights->at[i].weight, delta, &sum)) return false;
        weights->at[i].weight = sum;
        return true;
    }
    PUSH(weights, ((struct property_cert_weight){premise, delta}));
    return true;
}
static void linear_remove_zero_terms(struct property_cert_term_list *terms) {
    uint32_t out = 0;
    for (uint32_t i = 0; i < terms->count; i++)
        if (terms->at[i].coefficient) terms->at[out++] = terms->at[i];
    terms->count = out;
}
static bool linear_combine(const struct property_cert_linear_row *positive, __int128 pm,
                           const struct property_cert_linear_row *negative, __int128 nm,
                           struct property_cert_linear_row *out) {
    *out = (struct property_cert_linear_row){};
    __int128 a, b;
    if (__builtin_mul_overflow(positive->inequality.rhs, pm, &a)
        || __builtin_mul_overflow(negative->inequality.rhs, nm, &b)
        || __builtin_add_overflow(a, b, &out->inequality.rhs)) return false;
    EACH(t, positive->inequality.terms)
        if (__builtin_mul_overflow(t->coefficient, pm, &a)
            || !linear_add_term(&out->inequality.terms, t->name, a)) return false;
    EACH(t, negative->inequality.terms)
        if (__builtin_mul_overflow(t->coefficient, nm, &a)
            || !linear_add_term(&out->inequality.terms, t->name, a)) return false;
    EACH(w, positive->witness) {
        unsigned __int128 product;
        if (__builtin_mul_overflow(w->weight, (unsigned __int128)pm, &product)
            || !linear_add_weight(&out->witness, w->premise, product)) return false;
    }
    EACH(w, negative->witness) {
        unsigned __int128 product;
        if (__builtin_mul_overflow(w->weight, (unsigned __int128)nm, &product)
            || !linear_add_weight(&out->witness, w->premise, product)) return false;
    }
    linear_remove_zero_terms(&out->inequality.terms);
    unsigned __int128 g = linear_gcd(0, linear_abs(out->inequality.rhs));
    EACH(t, out->inequality.terms)
        g = linear_gcd(g, linear_abs(t->coefficient));
    EACH(w, out->witness) g = linear_gcd(g, w->weight);
    if (g > 1) {
        if (g > (((unsigned __int128)1 << 127) - 1)) return false;
        __int128 divisor = (__int128)g;
        out->inequality.rhs /= divisor;
        EACH(t, out->inequality.terms) t->coefficient /= divisor;
        EACH(w, out->witness) w->weight /= g;
    }
    return true;
}
static bool linear_has_no_terms(const struct property_cert_ineq *iq) {
    return iq->terms.count == 0;
}
static struct property_cert_weight_list linear_empty(void) { return (struct property_cert_weight_list){}; }

struct property_cert_weight_list properties_cert_linear_solve(
    const struct property_cert_ineq_list *ineqs, struct property_cert_linear_budget *budget) {
    struct property_cert_linear_row_list rows = {};
    for (uint32_t i = 0; i < ineqs->count; i++) {
        if (!linear_take(budget)) return linear_empty();
        struct property_cert_ineq iq = ineqs->at[i];
        struct property_cert_term_list normalized = {};
        EACH(t, iq.terms) if (t->coefficient
            && !linear_add_term(&normalized, t->name, t->coefficient)) return linear_empty();
        linear_remove_zero_terms(&normalized);
        iq.terms = normalized;
        struct property_cert_weight_list witness = {};
        PUSH(&witness, ((struct property_cert_weight){i, 1}));
        if (linear_has_no_terms(&iq) && iq.rhs < 0) return witness;
        PUSH(&rows, ((struct property_cert_linear_row){iq, witness}));
    }
    while (rows.count) {
        struct slice var = {};
        bool has_var = false;
        EACH(r, rows) EACH(t, r->inequality.terms)
            if (!has_var || slice_compare(t->name, var) < 0) { var=t->name; has_var=true; }
        if (!has_var) break;
        struct property_cert_linear_row_list pos = {}, neg = {}, rest = {};
        EACH(r, rows) {
            __int128 coefficient = 0;
            EACH(t, r->inequality.terms) if (slice_equal(t->name,var)) coefficient=t->coefficient;
            if (coefficient > 0) PUSH(&pos, *r);
            else if (coefficient < 0) PUSH(&neg, *r);
            else PUSH(&rest, *r);
        }
        EACH(p, pos) EACH(n, neg) {
            if (!linear_take(budget)) return linear_empty();
            __int128 pc=0,nc=0;
            EACH(t,p->inequality.terms) if(slice_equal(t->name,var)) pc=t->coefficient;
            EACH(t,n->inequality.terms) if(slice_equal(t->name,var)) {
                if(__builtin_sub_overflow((__int128)0,t->coefficient,&nc)) return linear_empty();
            }
            unsigned __int128 gcd=linear_gcd((unsigned __int128)pc,(unsigned __int128)nc);
            struct property_cert_linear_row combined;
            if (!linear_combine(p,nc/(__int128)gcd,n,pc/(__int128)gcd,&combined)) continue;
            if (linear_has_no_terms(&combined.inequality) && combined.inequality.rhs < 0)
                return combined.witness;
            if (rest.count < 128) PUSH(&rest, combined);
        }
        rows=rest;
    }
    EACH(r, rows) if (linear_has_no_terms(&r->inequality) && r->inequality.rhs < 0)
        return r->witness;
    return linear_empty();
}
struct property_cert_linear_bounds properties_cert_linear_infer_bounds(
    const struct property_cert_ineq_list *ineqs, struct slice variable) {
    struct property_cert_linear_bounds b = {};
    EACH(iq, *ineqs) {
        if (iq->terms.count != 1 || !slice_equal(iq->terms.at[0].name, variable)) continue;
        __int128 c=iq->terms.at[0].coefficient, bound;
        if (c > 0) {
            bound=iq->rhs/c;
            if (iq->rhs%c < 0) bound--;
            if (!b.has_hi || bound < b.hi) { b.has_hi=true; b.hi=bound; }
        } else if (c < 0) {
            __int128 neg_rhs, numerator, denominator;
            if (__builtin_sub_overflow((__int128)0,c,&denominator)
                || __builtin_sub_overflow((__int128)0,iq->rhs,&neg_rhs)
                || __builtin_sub_overflow(neg_rhs,c,&numerator)
                || __builtin_sub_overflow(numerator,1,&numerator)) continue;
            bound=numerator/denominator;
            if (numerator%denominator < 0) bound--;
            if (!b.has_lo || bound > b.lo) { b.has_lo=true; b.lo=bound; }
        }
    }
    return b;
}
