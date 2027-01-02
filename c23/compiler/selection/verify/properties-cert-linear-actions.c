// contract/certify/src/vc.rs; caller owns all values in its session arena.
#include "properties-cert-linear-actions.h"

static bool act_eq(struct slice a,struct slice b){return slice_equal(a,b);}
static bool act_fail(struct slice *error,struct slice text){if(error)*error=text;return false;}
// Source identifiers cannot contain this control byte, so parameters cannot alias pre-state atoms.
static struct slice act_pre_symbol(struct slice name) {
    return format("\x1fpre-state::{}", name);
}
static void act_bind(struct property_cert_linear_binding_list *bindings,struct slice name,
                     struct property_cert_linear_value value) {
    EACH(binding,*bindings) if(act_eq(binding->name,name)) {
        binding->value=value;
        return;
    }
    PUSH(bindings,((struct property_cert_linear_binding){name,value}));
}
static bool act_const_int(const struct expr *e,__int128 *out) {
    if(e->kind==EXPR_NUMBER&&isfinite(e->number.value)&&trunc(e->number.value)==e->number.value
       &&fabs(e->number.value)<=9007199254740991.0){*out=(__int128)e->number.value;return true;}
    if(e->kind==EXPR_TYPED)return act_const_int(e->typed.value,out);
    if(e->kind==EXPR_UNARY&&e->unary.op==UN_OP_NEG) {
        __int128 value;if(!act_const_int(e->unary.operand,&value))return false;
        return !__builtin_sub_overflow((__int128)0,value,out);
    }
    return false;
}
static bool act_preserves_integer_state_expr(const struct expr *e,struct slice name) {
    __int128 constant;
    if(act_const_int(e,&constant)) return true;
    if(e->kind==EXPR_IDENT) return act_eq(e->ident.name,name);
    if(e->kind==EXPR_UNARY&&e->unary.op==UN_OP_NEG)
        return act_preserves_integer_state_expr(e->unary.operand,name);
    if(e->kind!=EXPR_BINARY) return false;
    const struct expr *left=e->binary.left,*right=e->binary.right;
    bool left_state=act_preserves_integer_state_expr(left,name);
    bool right_state=act_preserves_integer_state_expr(right,name);
    __int128 left_value=0,right_value=0;
    bool left_constant=act_const_int(left,&left_value);
    bool right_constant=act_const_int(right,&right_value);
    if(e->binary.op==BIN_OP_ADD)
        return (left_state&&right_constant)||(left_constant&&right_state);
    if(e->binary.op==BIN_OP_SUB)
        return (left_state&&right_constant)||(left_constant&&right_state);
    if(e->binary.op==BIN_OP_MUL)
        return (left_state&&right_constant&&right_value>=-1&&right_value<=1)
            ||(left_constant&&right_state&&left_value>=-1&&left_value<=1);
    return false;
}
static bool act_preserves_integer_state_stmts(struct stmt_list stmts,struct slice name) {
    EACH(stmt,stmts) switch(stmt->kind) {
    case STMT_ASSIGN:
        if(act_eq(stmt->assign.target,name)
           &&!act_preserves_integer_state_expr(&stmt->assign.expr,name)) return false;
        break;
    case STMT_IF:
        if(!act_preserves_integer_state_stmts(stmt->if_.then,name)
           ||!act_preserves_integer_state_stmts(stmt->if_.otherwise,name)) return false;
        break;
    case STMT_MATCH:
        if(!act_preserves_integer_state_stmts(stmt->match.some.second,name)
           ||!act_preserves_integer_state_stmts(stmt->match.none,name)) return false;
        break;
    case STMT_MATCH_ARMS:
        EACH(arm,stmt->match_arms.arms)
            if(!act_preserves_integer_state_stmts(arm->body,name)) return false;
        break;
    case STMT_CALL:
        if(!act_preserves_integer_state_stmts(stmt->call.body,name)) return false;
        break;
    default:
        break;
    }
    return true;
}
static bool act_preserves_integer_state(const struct ast_component *component,struct slice name) {
    // The initializer proves a domain only when every component writer preserves it.
    EACH(action,component->actions)
        if(!act_preserves_integer_state_stmts(action->body,name)) return false;
    return true;
}
static bool act_definitely_string(const struct expr *e);
static bool act_numeric_or_unknown(const struct expr *e) {
    if(e->kind==EXPR_TYPED) {
        if(e->typed.type.kind==TYPE_EXPR_NAMED)
            return slice_equal(e->typed.type.named.name,TEXT("number"));
        return false;
    }
    if(e->kind==EXPR_BINARY&&e->binary.op==BIN_OP_ADD
       &&(act_definitely_string(e->binary.left)||act_definitely_string(e->binary.right)))
        return false;
    switch(e->kind) {
    case EXPR_STR: case EXPR_TEMPLATE: case EXPR_BOOL: case EXPR_NONE: case EXPR_LIST:
    case EXPR_SOME: case EXPR_ENUM_VARIANT:
        return false;
    default:
        return true;
    }
}
static bool act_definitely_string(const struct expr *e) {
    if(e->kind==EXPR_TYPED)
        return e->typed.type.kind==TYPE_EXPR_NAMED
            &&slice_equal(e->typed.type.named.name,TEXT("string"));
    if(e->kind==EXPR_STR||e->kind==EXPR_TEMPLATE) return true;
    return e->kind==EXPR_BINARY&&e->binary.op==BIN_OP_ADD
        &&(act_definitely_string(e->binary.left)||act_definitely_string(e->binary.right));
}
static bool act_proves_finite_numeric(const struct expr *e) {
    if(e->kind==EXPR_TYPED)
        return e->typed.type.kind==TYPE_EXPR_NAMED
            &&slice_equal(e->typed.type.named.name,TEXT("number"))
            &&act_proves_finite_numeric(e->typed.value);
    if(e->kind==EXPR_NUMBER) return isfinite(e->number.value);
    if(e->kind==EXPR_UNARY&&e->unary.op==UN_OP_NEG)
        return act_proves_finite_numeric(e->unary.operand);
    return false;
}
static void copy_terms(struct property_cert_term_list *to,struct property_cert_term_list from){*to=(struct property_cert_term_list){};EACH(x,from)PUSH(to,*x);}
static struct property_cert_linear_state act_copy(const struct property_cert_linear_state *in) {
    struct property_cert_linear_state out=*in;
    out.domains=(struct property_cert_domain_list){};
    EACH(x,in->domains)PUSH(&out.domains,*x);
    out.ineqs=(struct property_cert_ineq_list){};
    EACH(x,in->ineqs){struct property_cert_ineq y=*x;copy_terms(&y.terms,x->terms);PUSH(&out.ineqs,y);}
    out.bools=(struct property_cert_bool_list){};EACH(x,in->bools)PUSH(&out.bools,*x);
    out.eqs=(struct property_cert_eq_list){};EACH(x,in->eqs)PUSH(&out.eqs,*x);
    out.neqs=(struct property_cert_eq_list){};EACH(x,in->neqs)PUSH(&out.neqs,*x);
    out.safe_checks=(struct property_cert_arith_list){};EACH(x,in->safe_checks)PUSH(&out.safe_checks,*x);
    out.slots=(struct property_cert_linear_binding_list){};EACH(x,in->slots)PUSH(&out.slots,*x);
    return out;
}
static void act_remove_slot(struct property_cert_linear_binding_list *slots,struct slice name) {
    for(uint32_t i=0;i<slots->count;i++)if(act_eq(slots->at[i].name,name)){REMOVE(slots,i,1);return;}
}
static bool act_block(const struct property_cert_linear_state *initial,struct stmt_list stmts,
                      const struct property_cert_linear_env *old,struct property_cert_linear_budget *budget,
                      property_cert_linear_hook hook,void *context,
                      struct property_cert_linear_state_list *result,struct slice *error) {
    struct property_cert_linear_state_list states={};PUSH(&states,act_copy(initial));
    EACH(stmt,stmts) {
        budget->visited++;
        if(!budget->remaining)return act_fail(error,TEXT("step budget exhausted"));
        budget->remaining--;
        struct property_cert_linear_state_list next={};
        EACH(state,states) {
            struct property_cert_linear_state st=act_copy(state);
            if(stmt->kind==STMT_ASSIGN||stmt->kind==STMT_LET) {
                struct slice name=stmt->kind==STMT_ASSIGN?stmt->assign.target:stmt->let.name;
                const struct expr *expr=stmt->kind==STMT_ASSIGN?&stmt->assign.expr:&stmt->let.expr;
                struct property_cert_linear_value value;
                if(!properties_cert_linear_eval(&st,expr,old,budget,&value,error))return false;
                bool exists=false;EACH(slot,st.slots)exists|=act_eq(slot->name,name);
                if(!exists&&stmt->kind==STMT_ASSIGN)return act_fail(error,format("unknown slot `{}`",name));
                PUSH(&st.slots,((struct property_cert_linear_binding){name,value}));
                if(exists) {for(uint32_t i=0;i+1<st.slots.count;i++)if(act_eq(st.slots.at[i].name,name)){st.slots.at[i]=st.slots.at[st.slots.count-1];st.slots.count--;break;}}
                PUSH(&next,st);
            } else if(stmt->kind==STMT_IF) {
                for(unsigned arm=0;arm<2;arm++) {
                    struct property_cert_linear_state branch=act_copy(&st);
                    if(!properties_cert_linear_assume(&branch,&stmt->if_.cond,old,arm!=0,budget,error))return false;
                    struct property_cert_linear_state_list branch_out={};
                    if(!act_block(&branch,arm?stmt->if_.otherwise:stmt->if_.then,old,budget,hook,context,&branch_out,error))return false;
                    EXTEND(&next,branch_out);
                }
            } else if(stmt->kind==STMT_SEND) {
                act_remove_slot(&st.slots,stmt->send.target);PUSH(&next,st);
            } else if(stmt->kind==STMT_COMMAND||stmt->kind==STMT_CALL) {
                struct slice name=stmt->kind==STMT_COMMAND?stmt->command.name:stmt->call.action;
                struct expr_list args=stmt->kind==STMT_COMMAND?stmt->command.args:stmt->call.args;
                if(!hook||!hook(context,&st,name,args,budget))return act_fail(error,TEXT("requires undischarged"));
                if(stmt->kind==STMT_CALL) {
                    struct property_cert_linear_state_list called={};
                    if(!act_block(&st,stmt->call.body,old,budget,hook,context,&called,error))return false;
                    EXTEND(&next,called);
                } else PUSH(&next,st);
            } else if(stmt->kind==STMT_REFRESH||stmt->kind==STMT_MORE||stmt->kind==STMT_RETRY) PUSH(&next,st);
            else return act_fail(error,TEXT("match outside linear fragment"));
        }
        states=next;
    }
    *result=states;return true;
}
bool properties_cert_linear_exec(const struct property_cert_linear_state *state,struct stmt_list stmts,
                                 const struct property_cert_linear_env *old,
                                 struct property_cert_linear_budget *budget,
                                 property_cert_linear_hook hook,void *context,
                                 struct property_cert_linear_state_list *out,struct slice *error) {
    return act_block(state,stmts,old,budget,hook,context,out,error);
}
bool properties_cert_linear_pre_state(const struct ast_component *component,const struct ast_action *action,
                                      struct slice_list capabilities,
                                      struct property_cert_linear_state *state,
                                      struct property_cert_linear_env *old,struct slice *error) {
    *state=(struct property_cert_linear_state){};*old=(struct property_cert_linear_env){};
    EACH(binding,component->states) {
        struct slice name=act_pre_symbol(binding->name);
        struct property_cert_linear_value value={.kind=PROPERTY_CERT_LINEAR_SYM,.symbol=name};
        if(binding->expr.kind==EXPR_BOOL)
            value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_BOOL,
                .boolean={.variable=name,.polarity=true}};
        else {
            __int128 literal;
            if(act_const_int(&binding->expr,&literal)
               &&act_preserves_integer_state(component,binding->name)) {
                struct property_cert_term_list terms={};PUSH(&terms,((struct property_cert_term){name,1}));
                PUSH(&state->domains,((struct property_cert_domain){name,true,true,false,0,0}));
                value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_INT,.integer={terms,0}};
            } else if(act_numeric_or_unknown(&binding->expr)) {
                bool finite=act_proves_finite_numeric(&binding->expr)
                    &&act_preserves_integer_state(component,binding->name);
                PUSH(&state->domains,((struct property_cert_domain){name,finite,false,false,0,0}));
            }
        }
        act_bind(&state->slots,binding->name,value);
        act_bind(&old->values,binding->name,value);
    }
    EACH(param,action->params) {
        struct slice name=param->name;
        bool cap=(name.length&&name.at[0]=='@')||slice_starts(name,TEXT("capture_"));
        EACH(candidate,capabilities)cap|=act_eq(*candidate,name);
        bool bool_type=param->ty.some&&param->ty.value.kind==TYPE_EXPR_NAMED
            &&act_eq(param->ty.value.named.name,TEXT("bool"));
        bool named_type=param->ty.some&&param->ty.value.kind==TYPE_EXPR_NAMED;
        bool number_type=!named_type||act_eq(param->ty.value.named.name,TEXT("number"));
        struct property_cert_linear_value value;
        if(bool_type)value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_BOOL,
            .boolean={.variable=name,.polarity=true}};
        else if(!number_type)value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_SYM,.symbol=name};
        else {
            PUSH(&state->domains,((struct property_cert_domain){name,param->ty.some&&!cap,false,false,0,0}));
            struct property_cert_term_list terms={};PUSH(&terms,((struct property_cert_term){name,1}));
            value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_INT,.integer={terms,0}};
        }
        act_bind(&state->slots,name,value);
        act_bind(&old->values,name,value);
    }
    (void)error;return true;
}
