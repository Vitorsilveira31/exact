// contract/certify/src/vc.rs; caller owns all values in its session arena.
#include "properties-cert-linear-state.h"

// A certificate keeps the premises of its own branch. Each new goal appends its
// negation to private lists; arithmetic builds fresh terms for each expression.
struct property_cert_linear_state properties_cert_linear_fork(
    const struct property_cert_linear_state *state) {
    struct property_cert_linear_state fork = {};
    EXTEND(&fork.domains, state->domains);
    EXTEND(&fork.ineqs, state->ineqs);
    EXTEND(&fork.bools, state->bools);
    EXTEND(&fork.eqs, state->eqs);
    EXTEND(&fork.neqs, state->neqs);
    EXTEND(&fork.safe_checks, state->safe_checks);
    EXTEND(&fork.slots, state->slots);
    return fork;
}

static bool linear_eq(struct slice a, struct slice b) { return slice_equal(a,b); }
static bool linear_fail(struct slice *error, struct slice text) {
    if (error) *error=text;
    return false;
}
static bool linear_step(struct property_cert_linear_budget *budget, struct slice *error) {
    budget->visited++;
    (void)error;
    return true;
}
static void linear_assume_constant_bool(struct property_cert_linear_state *s, bool value) {
    PUSH(&s->bools, ((struct property_cert_bool){TEXT("$t"), value}));
    PUSH(&s->bools, ((struct property_cert_bool){TEXT("$t"), true}));
}
static const struct property_cert_domain *linear_domain(const struct property_cert_linear_state *s,
                                                         struct slice name) {
    EACH(d,s->domains) if(linear_eq(d->name,name)) return d;
    return nullptr;
}
static struct property_cert_linear_value *linear_binding(struct property_cert_linear_binding_list *list,
                                                          struct slice name) {
    EACH(b,*list) if(linear_eq(b->name,name)) return &b->value;
    return nullptr;
}
static const struct property_cert_linear_value *linear_lookup(
    const struct property_cert_linear_binding_list *list, struct slice name) {
    EACH(b,*list) if(linear_eq(b->name,name)) return &b->value;
    return nullptr;
}
static bool linear_form_add(struct property_cert_linear_form *out,
                            const struct property_cert_linear_form *a,
                            const struct property_cert_linear_form *b, __int128 sign) {
    *out=*a;
    struct property_cert_term_list copied={};
    EACH(t,a->terms) PUSH(&copied,*t);
    out->terms=copied;
    __int128 product;
    if(__builtin_mul_overflow(b->constant,sign,&product)
       ||__builtin_add_overflow(out->constant,product,&out->constant)) return false;
    EACH(t,b->terms) {
        if(__builtin_mul_overflow(t->coefficient,sign,&product)) return false;
        bool found=false;
        EACH(x,out->terms) if(linear_eq(x->name,t->name)) {
            if(__builtin_add_overflow(x->coefficient,product,&x->coefficient)) return false;
            found=true; break;
        }
        if(!found) PUSH(&out->terms,((struct property_cert_term){t->name,product}));
    }
    uint32_t n=0;
    for(uint32_t i=0;i<out->terms.count;i++)
        if(out->terms.at[i].coefficient) out->terms.at[n++]=out->terms.at[i];
    out->terms.count=n;
    return true;
}
static bool linear_scale(struct property_cert_linear_form *out,
                         const struct property_cert_linear_form *form, __int128 k) {
    *out=*form;
    struct property_cert_term_list copied={};
    EACH(t,form->terms) PUSH(&copied,*t);
    out->terms=copied;
    if(__builtin_mul_overflow(form->constant,k,&out->constant)) return false;
    EACH(t,out->terms) if(__builtin_mul_overflow(t->coefficient,k,&t->coefficient)) return false;
    uint32_t n=0;
    for(uint32_t i=0;i<out->terms.count;i++)
        if(out->terms.at[i].coefficient) out->terms.at[n++]=out->terms.at[i];
    out->terms.count=n;
    return true;
}
static bool linear_require_fi(const struct property_cert_linear_state *s,
                              const struct property_cert_linear_form *form, struct slice *error) {
    EACH(t,form->terms) {
        const struct property_cert_domain *d=linear_domain(s,t->name);
        if(!d) return linear_fail(error,format("`{}` lacks integrality",t->name));
        if(!d->finite) return linear_fail(error,format("`{}` lacks finiteness (NaN)",t->name));
        if(!d->integral) return linear_fail(error,format("`{}` lacks integrality",t->name));
    }
    return true;
}
static bool linear_form_bounds(const struct property_cert_linear_state *s,
                               const struct property_cert_linear_form *form,
                               __int128 *lo,__int128 *hi) {
    *lo=form->constant;*hi=form->constant;
    EACH(t,form->terms) {
        const struct property_cert_domain *d=linear_domain(s,t->name);
        struct property_cert_linear_bounds inferred=properties_cert_linear_infer_bounds(&s->ineqs,t->name);
        bool has_lo=(d&&d->has_bounds)||inferred.has_lo;
        bool has_hi=(d&&d->has_bounds)||inferred.has_hi;
        if(!has_lo||!has_hi)return false;
        __int128 vlo=d&&d->has_bounds?d->lo:inferred.lo;
        __int128 vhi=d&&d->has_bounds?d->hi:inferred.hi;
        if(inferred.has_lo&&inferred.lo>vlo)vlo=inferred.lo;
        if(inferred.has_hi&&inferred.hi<vhi)vhi=inferred.hi;
        __int128 x,y,low,high;
        if(vlo>vhi||__builtin_mul_overflow(vlo,t->coefficient,&x)
           ||__builtin_mul_overflow(vhi,t->coefficient,&y))return false;
        low=x<y?x:y;high=x>y?x:y;
        if(__builtin_add_overflow(*lo,low,lo)||__builtin_add_overflow(*hi,high,hi))return false;
    }
    return true;
}
static struct slice linear_witness_var(struct property_cert_linear_state *s,
                                       const struct property_cert_linear_form *form,
                                       __int128 lo,__int128 hi) {
    if(form->terms.count)return form->terms.at[0].name;
    if(s->domains.count)return s->domains.at[0].name;
    struct slice name=TEXT("$c");
    PUSH(&s->domains,((struct property_cert_domain){name,true,true,true,lo,hi}));
    return name;
}
static bool linear_record_safe(struct property_cert_linear_state *s,enum bin_op op,
                               const struct property_cert_linear_form *a,
                               const struct property_cert_linear_form *b,struct slice *error) {
    __int128 al,ah,bl,bh,lo,hi;
    if(!linear_form_bounds(s,a,&al,&ah)||!linear_form_bounds(s,b,&bl,&bh))
        return linear_fail(error,TEXT("cannot prove binary64 safe-integer bound ±(2^53 - 1)"));
    const struct property_cert_linear_form *lhs_form=a,*rhs_form=b;
    enum property_cert_arith_kind kind;
    if(op==BIN_OP_ADD) {
        kind=PROPERTY_CERT_ADD;
        if(__builtin_add_overflow(al,bl,&lo)||__builtin_add_overflow(ah,bh,&hi))
            return linear_fail(error,TEXT("cannot prove binary64 safe-integer bound ±(2^53 - 1)"));
    } else if(op==BIN_OP_SUB) {
        kind=PROPERTY_CERT_SUB;
        if(__builtin_sub_overflow(al,bh,&lo)||__builtin_sub_overflow(ah,bl,&hi))
            return linear_fail(error,TEXT("cannot prove binary64 safe-integer bound ±(2^53 - 1)"));
    } else {
        const struct property_cert_linear_form *variable=a,*constant=b;
        __int128 vl=al,vh=ah,k;
        if(b->terms.count) { variable=b;constant=a;vl=bl;vh=bh; }
        if(constant->terms.count)return linear_fail(error,TEXT("unsupported: nonlinear `*`"));
        k=constant->constant;kind=PROPERTY_CERT_MUL_CONST;
        __int128 x,y;
        if(__builtin_mul_overflow(vl,k,&x)||__builtin_mul_overflow(vh,k,&y))
            return linear_fail(error,TEXT("cannot prove binary64 safe-integer bound ±(2^53 - 1)"));
        lo=x<y?x:y;hi=x>y?x:y;
        al=vl;ah=vh;bl=k;bh=k;lhs_form=variable;rhs_form=constant;
    }
    if(lo<PROPERTY_CERT_SAFE_INT_MIN||hi>PROPERTY_CERT_SAFE_INT_MAX
       ||al<PROPERTY_CERT_SAFE_INT_MIN||ah>PROPERTY_CERT_SAFE_INT_MAX
       ||bl<PROPERTY_CERT_SAFE_INT_MIN||bh>PROPERTY_CERT_SAFE_INT_MAX)
        return linear_fail(error,TEXT("cannot prove binary64 safe-integer bound ±(2^53 - 1)"));
    struct slice lhs=linear_witness_var(s,lhs_form,al,ah),rhs={};
    if(rhs_form->terms.count)rhs=rhs_form->terms.at[0].name;
    struct property_cert_arith check={.op=kind,.lhs_var=lhs,.rhs_var={rhs_form->terms.count!=0,rhs},
        .lhs_lo=al,.lhs_hi=ah,.rhs_lo=bl,.rhs_hi=bh,.out_lo=lo,.out_hi=hi,
        .multiplier=kind==PROPERTY_CERT_MUL_CONST?bl:0};
    PUSH(&s->safe_checks,check);
    return true;
}
static bool linear_const(const struct expr *e, __int128 *out) {
    if(e->kind==EXPR_NUMBER && isfinite(e->number.value) && trunc(e->number.value)==e->number.value
       && fabs(e->number.value)<=9007199254740991.0) { *out=(__int128)e->number.value; return true; }
    if(e->kind==EXPR_TYPED) return linear_const(e->typed.value,out);
    if(e->kind==EXPR_UNARY && e->unary.op==UN_OP_NEG) {
        __int128 x; if(!linear_const(e->unary.operand,&x)) return false;
        return !__builtin_sub_overflow((__int128)0,x,out);
    }
    return false;
}
static bool linear_bad_call(struct slice name) {
    static const struct slice names[]={
        TEXT("sin"),TEXT("cos"),TEXT("tan"),TEXT("asin"),TEXT("acos"),TEXT("atan"),TEXT("atan2"),
        TEXT("sqrt"),TEXT("pow"),TEXT("exp"),TEXT("log"),TEXT("log10"),TEXT("floor"),TEXT("ceil"),
        TEXT("round"),TEXT("sum"),TEXT("map"),TEXT("filter"),TEXT("every"),TEXT("reduce"),TEXT("flatMap")
    };
    for(size_t i=0;i<sizeof names/sizeof *names;i++) if(linear_eq(names[i],name)) return true;
    return false;
}
bool properties_cert_linear_supported(const struct expr *e, uint64_t *visited, struct slice *error) {
    (*visited)++;
    if(e->kind==EXPR_NUMBER && (!isfinite(e->number.value)||trunc(e->number.value)!=e->number.value
       ||fabs(e->number.value)>9007199254740991.0))
        return linear_fail(error,format("unsupported: non-integral `{}`",e->number.value));
    if(e->kind==EXPR_BINARY) {
        if(e->binary.op==BIN_OP_DIV||e->binary.op==BIN_OP_REM)
            return linear_fail(error,TEXT("unsupported: division/remainder"));
        if(e->binary.op==BIN_OP_MUL) {
            if(!properties_cert_linear_supported(e->binary.left,visited,error)
               ||!properties_cert_linear_supported(e->binary.right,visited,error)) return false;
            __int128 ignored;
            return linear_const(e->binary.left,&ignored)||linear_const(e->binary.right,&ignored)
                ||linear_fail(error,TEXT("unsupported: nonlinear `*`"));
        }
    }
    if(e->kind==EXPR_CALL && linear_bad_call(e->call.name))
        return linear_fail(error,format("unsupported: `{}`",e->call.name));
    struct expr_ref_list children=expr_operands(e);
    EACH(child,children) if(!properties_cert_linear_supported(*child,visited,error)) return false;
    return true;
}
static bool linear_eval_inner(struct property_cert_linear_state *s,const struct expr *e,
                              const struct property_cert_linear_env *old,
                              struct property_cert_linear_budget *budget,
                              struct property_cert_linear_value *out,struct slice *error) {
    if(!linear_step(budget,error)) return false;
    __int128 c;
    switch(e->kind) {
    case EXPR_NUMBER:
        if(!linear_const(e,&c)) return linear_fail(error,TEXT("unsupported number"));
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_INT,.integer={.constant=c}};
        return true;
    case EXPR_BOOL:
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_BOOL,
            .boolean={.polarity=true,.literal=e->bool_.value}};
        return true;
    case EXPR_STR:
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_SYM,
            .symbol=format("str::{}",e->str.text)};
        return true;
    case EXPR_ENUM_VARIANT:
        if(e->enum_variant.args.count) return linear_fail(error,TEXT("an enum value with a payload"));
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_SYM,
            .symbol=format("tag::{}::{}",e->enum_variant.enum_name,e->enum_variant.variant)};
        return true;
    case EXPR_TYPED: return linear_eval_inner(s,e->typed.value,old,budget,out,error);
    case EXPR_IDENT: {
        const struct property_cert_linear_value *v=linear_lookup(&s->slots,e->ident.name);
        if(v) { *out=*v; return true; }
        const struct property_cert_domain *d=linear_domain(s,e->ident.name);
        if(d && d->finite) {
            struct property_cert_term_list terms={};
            PUSH(&terms,((struct property_cert_term){e->ident.name,1}));
            *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_INT,.integer={terms,0}};
            return true;
        }
        if(d) return linear_fail(error,format("`{}` lacks finiteness (NaN)",e->ident.name));
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_SYM,.symbol=e->ident.name};
        return true;
    }
    case EXPR_CALL:
        if(slice_equal(e->call.name,TEXT("old"))&&e->call.args.count==1
           &&e->call.args.at[0].kind==EXPR_IDENT) {
            const struct property_cert_linear_value *v=linear_lookup(&old->values,e->call.args.at[0].ident.name);
            if(v) { *out=*v; return true; }
            return linear_fail(error,format("unknown `old({})`",e->call.args.at[0].ident.name));
        }
        return linear_fail(error,TEXT("outside linear fragment"));
    case EXPR_UNARY: {
        struct property_cert_linear_value v;
        if(!linear_eval_inner(s,e->unary.operand,old,budget,&v,error)) return false;
        if(e->unary.op==UN_OP_NOT && v.kind==PROPERTY_CERT_LINEAR_BOOL) {
            if (v.boolean.variable.length)
                v.boolean.polarity = !v.boolean.polarity;
            else
                v.boolean.literal = !v.boolean.literal;
            *out=v; return true;
        }
        if(e->unary.op==UN_OP_NEG && v.kind==PROPERTY_CERT_LINEAR_INT) {
            struct property_cert_linear_form f;
            struct property_cert_linear_form zero={};
            if(!linear_form_add(&f,&zero,&v.integer,-1)) return linear_fail(error,TEXT("overflow"));
            v.integer=f; *out=v; return true;
        }
        return linear_fail(error,e->unary.op==UN_OP_NEG?TEXT("neg on non-number"):TEXT("not on non-bool"));
    }
    case EXPR_BINARY: {
        enum bin_op op=e->binary.op;
        struct property_cert_linear_value a,b;
        if(op!=BIN_OP_ADD&&op!=BIN_OP_SUB&&op!=BIN_OP_MUL)
            return linear_fail(error,TEXT("outside linear fragment"));
        if(!linear_eval_inner(s,e->binary.left,old,budget,&a,error)
           ||!linear_eval_inner(s,e->binary.right,old,budget,&b,error)) return false;
        if(a.kind!=PROPERTY_CERT_LINEAR_INT||b.kind!=PROPERTY_CERT_LINEAR_INT)
            return linear_fail(error,TEXT("non-int"));
        if(!linear_require_fi(s,&a.integer,error)||!linear_require_fi(s,&b.integer,error)) return false;
        if(!linear_record_safe(s,op,&a.integer,&b.integer,error))return false;
        struct property_cert_linear_form f;
        bool ok=op==BIN_OP_ADD?linear_form_add(&f,&a.integer,&b.integer,1)
            :op==BIN_OP_SUB?linear_form_add(&f,&a.integer,&b.integer,-1)
            :(!b.integer.terms.count?linear_scale(&f,&a.integer,b.integer.constant)
            :(!a.integer.terms.count&&linear_scale(&f,&b.integer,a.integer.constant)));
        if(!ok) return linear_fail(error,op==BIN_OP_MUL?TEXT("unsupported: nonlinear `*`"):TEXT("overflow"));
        *out=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_INT,.integer=f};
        return true;
    }
    default: return linear_fail(error,TEXT("outside linear fragment"));
    }
}
bool properties_cert_linear_eval(struct property_cert_linear_state *s,const struct expr *e,
                                 const struct property_cert_linear_env *old,
                                 struct property_cert_linear_budget *budget,
                                 struct property_cert_linear_value *out,struct slice *error) {
    budget->visited++;
    uint64_t visited=0;
    if(!properties_cert_linear_supported(e,&visited,error)) {
        budget->visited+=visited;
        return false;
    }
    budget->visited+=visited;
    return linear_eval_inner(s,e,old,budget,out,error);
}
static bool linear_push_ineq(struct property_cert_linear_state *s,
                             const struct property_cert_linear_form *a,
                             const struct property_cert_linear_form *b,bool strict,
                             struct slice *error) {
    struct property_cert_linear_form d;
    __int128 negated, rhs;
    if (!linear_form_add(&d, a, b, -1)
        || __builtin_sub_overflow((__int128)0, d.constant, &negated)
        || __builtin_sub_overflow(negated, (__int128)strict, &rhs))
        return linear_fail(error,TEXT("overflow"));
    PUSH(&s->ineqs, ((struct property_cert_ineq){d.terms, rhs}));
    return true;
}
static bool linear_assume_cmp(struct property_cert_linear_state *s,enum bin_op op,
                              struct property_cert_linear_value a,struct property_cert_linear_value b,
                              struct slice *error) {
    if(a.kind==PROPERTY_CERT_LINEAR_INT&&b.kind==PROPERTY_CERT_LINEAR_INT) {
        if(!linear_require_fi(s,&a.integer,error)||!linear_require_fi(s,&b.integer,error)) return false;
        switch(op) {
        case BIN_OP_LE:return linear_push_ineq(s,&a.integer,&b.integer,false,error);
        case BIN_OP_LT:return linear_push_ineq(s,&a.integer,&b.integer,true,error);
        case BIN_OP_GE:return linear_push_ineq(s,&b.integer,&a.integer,false,error);
        case BIN_OP_GT:return linear_push_ineq(s,&b.integer,&a.integer,true,error);
        case BIN_OP_EQ:return linear_push_ineq(s,&a.integer,&b.integer,false,error)
            &&linear_push_ineq(s,&b.integer,&a.integer,false,error);
        default:return linear_fail(error,TEXT("disjunctive `!=`"));
        }
    }
    if(a.kind==PROPERTY_CERT_LINEAR_SYM&&b.kind==PROPERTY_CERT_LINEAR_SYM) {
        if(op==BIN_OP_EQ) {
            PUSH(&s->eqs,((struct property_cert_eq){a.symbol,b.symbol}));
            return true;
        }
        if(op==BIN_OP_NE) {
            PUSH(&s->neqs,((struct property_cert_eq){a.symbol,b.symbol}));
            return true;
        }
        return linear_fail(error,TEXT("ordered symbolic comparison"));
    }
    if(a.kind==PROPERTY_CERT_LINEAR_BOOL&&b.kind==PROPERTY_CERT_LINEAR_BOOL) {
        if(!a.boolean.variable.length&&!b.boolean.variable.length) {
            linear_assume_constant_bool(s, (a.boolean.literal==b.boolean.literal)==(op==BIN_OP_EQ));
            return true;
        }
        if(a.boolean.variable.length&&b.boolean.variable.length==0) {
            PUSH(&s->bools,((struct property_cert_bool){a.boolean.variable,
                (a.boolean.polarity==b.boolean.literal)==(op==BIN_OP_EQ)})); return true;
        }
        if(b.boolean.variable.length&&a.boolean.variable.length==0) {
            PUSH(&s->bools,((struct property_cert_bool){b.boolean.variable,
                (b.boolean.polarity==a.boolean.literal)==(op==BIN_OP_EQ)})); return true;
        }
        if(slice_equal(a.boolean.variable,b.boolean.variable)) {
            linear_assume_constant_bool(s, (a.boolean.polarity==b.boolean.polarity)==(op==BIN_OP_EQ));
            return true;
        }
    }
    return linear_fail(error,TEXT("unsupported comparison"));
}
static bool linear_assume(struct property_cert_linear_state *s,const struct expr *e,
                          const struct property_cert_linear_env *old,bool neg,
                          struct property_cert_linear_budget *budget,struct slice *error) {
    if(!linear_step(budget,error)) return false;
    if(e->kind==EXPR_BOOL) {
        linear_assume_constant_bool(s, e->bool_.value^neg);
        return true;
    }
    if(e->kind==EXPR_UNARY&&e->unary.op==UN_OP_NOT)
        return linear_assume(s,e->unary.operand,old,!neg,budget,error);
    if(e->kind==EXPR_BINARY&&((e->binary.op==BIN_OP_AND&&!neg)||(e->binary.op==BIN_OP_OR&&neg)))
        return linear_assume(s,e->binary.left,old,neg,budget,error)
            &&linear_assume(s,e->binary.right,old,neg,budget,error);
    if(e->kind==EXPR_BINARY&&e->binary.op>=BIN_OP_EQ&&e->binary.op<=BIN_OP_GE) {
        struct property_cert_linear_value a,b;
        if(!properties_cert_linear_eval(s,e->binary.left,old,budget,&a,error)
           ||!properties_cert_linear_eval(s,e->binary.right,old,budget,&b,error)) return false;
        enum bin_op op=e->binary.op;
        if(neg) switch(op) {
        case BIN_OP_LT:op=BIN_OP_GE;break; case BIN_OP_LE:op=BIN_OP_GT;break;
        case BIN_OP_GT:op=BIN_OP_LE;break; case BIN_OP_GE:op=BIN_OP_LT;break;
        case BIN_OP_EQ:op=BIN_OP_NE;break; default:op=BIN_OP_EQ;break;
        }
        return linear_assume_cmp(s,op,a,b,error);
    }
    if(e->kind==EXPR_IDENT) {
        const struct property_cert_linear_value *v=linear_lookup(&s->slots,e->ident.name);
        if(v&&v->kind==PROPERTY_CERT_LINEAR_BOOL) {
            if(v->boolean.variable.length)
                PUSH(&s->bools,((struct property_cert_bool){v->boolean.variable,v->boolean.polarity^neg}));
            else linear_assume_constant_bool(s, v->boolean.literal^neg);
            return true;
        }
        return linear_fail(error,format("non-boolean `{}`",e->ident.name));
    }
    return linear_fail(error,TEXT("unsupported connective"));
}
bool properties_cert_linear_assume(struct property_cert_linear_state *s,const struct expr *e,
                                   const struct property_cert_linear_env *old,bool neg,
                                   struct property_cert_linear_budget *budget,struct slice *error) {
    return linear_assume(s,e,old,neg,budget,error);
}
static bool linear_reachable(const struct property_cert_eq_list *eqs,struct slice start,struct slice goal) {
    struct slice_list seen={},stack={}; PUSH(&seen,start); PUSH(&stack,start);
    while(stack.count) {
        struct slice current=stack.at[--stack.count];
        if(linear_eq(current,goal)) return true;
        EACH(e,*eqs) {
            struct slice next={};
            if(linear_eq(e->a,current)) next=e->b; else if(linear_eq(e->b,current)) next=e->a;
            if(!next.length) continue;
            bool had=false; EACH(v,seen) had|=linear_eq(*v,next);
            if(!had) { PUSH(&seen,next); PUSH(&stack,next); }
        }
    }
    return false;
}
bool properties_cert_linear_prove(const struct property_cert_linear_state *state,const struct expr *goal,
                                  const struct property_cert_linear_env *old,struct slice obligation,
                                  struct slice ir_digest,struct slice claim_digest,uint64_t step_limit,
                                  uint32_t checker_version,struct property_cert_linear_budget *budget,
                                  struct property_certificate *out,struct slice *error) {
    struct property_cert_linear_state refuted = properties_cert_linear_fork(state);
    if(!linear_assume(&refuted,goal,old,true,budget,error)) return false;
    struct property_cert_node leaf={};
    bool found=false;
    struct slice_list names={};
    EACH(b,refuted.bools) {
        bool seen=false; EACH(n,names) seen|=linear_eq(*n,b->name);
        if(!seen) PUSH(&names,b->name);
    }
    EACH(name,names) {
        unsigned mask=0; EACH(b,refuted.bools) if(linear_eq(b->name,*name)) mask|=b->value?1:2;
        if(mask==3) { leaf.kind=PROPERTY_CERT_BOOL_CONTRADICTION; leaf.bool_contradiction=*name; found=true; break; }
    }
    if(!found) {
        EACH(n,refuted.neqs) {
            const struct property_cert_domain *a=linear_domain(&refuted,n->a),*b=linear_domain(&refuted,n->b);
            if((a&&!a->finite)||(b&&!b->finite)) continue;
            if(linear_eq(n->a,n->b)||linear_reachable(&refuted.eqs,n->a,n->b)) {
                leaf.kind=PROPERTY_CERT_EQUALITY; leaf.equality.a=n->a; leaf.equality.b=n->b; found=true; break;
            }
        }
    }
    if(!found) {
        struct property_cert_weight_list weights=properties_cert_linear_solve(&refuted.ineqs,budget);
        if(weights.count) { leaf.kind=PROPERTY_CERT_FARKAS; leaf.farkas=weights; found=true; }
    }
    if(!found) return linear_fail(error,format("could not certify `{}`",obligation));
    struct property_cert_node root=leaf;
    if(refuted.safe_checks.count) {
        root=(struct property_cert_node){.kind=PROPERTY_CERT_SAFE_ARITH,
            .safe_arith={refuted.safe_checks,BOX(leaf)}};
    }
    *out=(struct property_certificate){.obligation=obligation,.ir_digest=ir_digest,.claim_digest=claim_digest,
        .step_limit=step_limit,.checker_version=checker_version,.domains=refuted.domains,
        .base_ineqs=refuted.ineqs,.base_bools=refuted.bools,.base_eqs=refuted.eqs,
        .base_neqs=refuted.neqs,.root=root};
    struct property_cert_validated validated={};
    if(!properties_cert_validate(out,&validated,error)) return false;
    return true;
}
