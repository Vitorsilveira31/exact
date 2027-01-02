// contract/certify/src/lib.rs; caller owns all values in its session arena.
#include "properties-cert-linear-producer.h"
#include "../../syntax/debug.h"
#include "../../base/outside.h"
#include "properties-cert-footprint.h"

static bool producer_eq(struct slice a,struct slice b){return slice_equal(a,b);}
static const uint64_t PRODUCER_MAX_CERT_STEPS=50000;
static const uint32_t PRODUCER_CHECKER_VERSION=1;
static bool producer_hook(void *context,const struct property_cert_linear_state *state,
                          struct slice name,struct expr_list args,
                          struct property_cert_linear_budget *budget) {
    (void)context;(void)state;(void)name;(void)args;(void)budget;return true;
}
static bool producer_goal_at(const struct property_cert_linear_state *state,const struct expr *goal,
                          const struct property_cert_linear_env *old,struct slice prefix,uint32_t *index,
                          struct slice ir,struct slice claim,uint64_t limit,uint32_t version,
                          struct property_cert_linear_budget *budget,
                          struct property_cert_linear_certificate_list *certs,struct slice *error) {
    if(goal->kind==EXPR_BINARY&&goal->binary.op==BIN_OP_AND) {
        return producer_goal_at(state,goal->binary.left,old,prefix,index,ir,claim,limit,version,budget,certs,error)
            &&producer_goal_at(state,goal->binary.right,old,prefix,index,ir,claim,limit,version,budget,certs,error);
    }
    struct slice obligation=format("{}::c{}",prefix,(*index)++);
    if(goal->kind==EXPR_BINARY&&goal->binary.op==BIN_OP_EQ) {
        struct property_cert_linear_state probe = properties_cert_linear_fork(state);
        struct property_cert_linear_value a,b;
        struct slice ignored={};
        if(properties_cert_linear_eval(&probe,goal->binary.left,old,budget,&a,&ignored)
           &&properties_cert_linear_eval(&probe,goal->binary.right,old,budget,&b,&ignored)
           &&a.kind==PROPERTY_CERT_LINEAR_INT&&b.kind==PROPERTY_CERT_LINEAR_INT) {
            struct expr le={.kind=EXPR_BINARY,.binary={.op=BIN_OP_LE,.left=goal->binary.left,.right=goal->binary.right}};
            struct expr ge={.kind=EXPR_BINARY,.binary={.op=BIN_OP_GE,.left=goal->binary.left,.right=goal->binary.right}};
            struct slice first=format("{}::le",obligation),second=format("{}::ge",obligation);
            struct property_certificate cert;
            if(!properties_cert_linear_prove(state,&le,old,first,ir,claim,limit,version,budget,&cert,error))return false;
            PUSH(certs,cert);
            if(!properties_cert_linear_prove(state,&ge,old,second,ir,claim,limit,version,budget,&cert,error))return false;
            PUSH(certs,cert);return true;
        }
    }
    struct property_certificate cert;
    if(!properties_cert_linear_prove(state,goal,old,obligation,ir,claim,limit,version,budget,&cert,error))return false;
    PUSH(certs,cert);return true;
}
static bool producer_goal(const struct property_cert_linear_state *state,const struct expr *goal,
                          const struct property_cert_linear_env *old,struct slice prefix,
                          struct slice ir,struct slice claim,uint64_t limit,uint32_t version,
                          struct property_cert_linear_budget *budget,
                          struct property_cert_linear_certificate_list *certs,struct slice *error) {
    uint32_t index=0;
    return producer_goal_at(state,goal,old,prefix,&index,ir,claim,limit,version,budget,certs,error);
}
static bool producer_run_action(const struct ast_action *action,const struct ast_component *component,
                                struct slice_list capabilities,const struct expr *invariant,const struct expr *goal,struct slice prefix,
                                struct slice ir,struct slice claim,uint64_t limit,uint32_t version,
                                struct property_cert_linear_budget *budget,
                                struct property_cert_linear_certificate_list *certs,struct slice *error) {
    bool discharged=properties_cert_linear_requires_discharged(component,action);
    if(action->requires.count&&!discharged)
        return (*error=TEXT("requires undischarged"),false);
    struct property_cert_linear_state state;struct property_cert_linear_env old;
    if(!properties_cert_linear_pre_state(component,action,capabilities,&state,&old,error))return false;
    if(invariant&&!properties_cert_linear_assume(&state,invariant,&old,false,budget,error))return false;
    if(action->requires.count&&discharged)
        EACH(requirement,action->requires)
            if(!properties_cert_linear_assume(&state,&requirement->expr,&old,false,budget,error))return false;
    struct property_cert_linear_state_list posts={};
    if(!properties_cert_linear_exec(&state,action->body,&old,budget,producer_hook,nullptr,&posts,error))return false;
    for(uint32_t i=0;i<posts.count;i++) {
        struct slice branch=format("{}::b{}",prefix,i);
        if(!producer_goal(&posts.at[i],goal,&old,branch,ir,claim,limit,version,budget,certs,error))return false;
    }
    return true;
}
static bool producer_boot(const struct ast_component *component,struct property_cert_linear_state *state,
                          struct property_cert_linear_env *old,struct property_cert_linear_budget *budget,
                          struct slice *error) {
    *state=(struct property_cert_linear_state){};*old=(struct property_cert_linear_env){};
    struct property_cert_linear_env empty={};
    EACH(binding,component->states) {
        struct property_cert_linear_value value;
        if(!properties_cert_linear_eval(state,&binding->expr,&empty,budget,&value,error))
            value=(struct property_cert_linear_value){.kind=PROPERTY_CERT_LINEAR_SYM,
                .symbol=format("boot_{}",binding->name)};
        struct property_cert_linear_binding item={binding->name,value};
        PUSH(&state->slots,item);PUSH(&old->values,item);
    }
    return true;
}
static bool producer_always(const struct ast_component *component,const struct expr *goal,
                            struct slice_list capabilities,struct slice name,struct slice ir,struct slice claim,uint64_t limit,
                            uint32_t version,struct property_cert_linear_budget *budget,
                            struct property_cert_linear_certificate_list *certs,struct slice *error) {
    struct slice_list reads={};
    properties_cert_expr_read_slots(component,goal,&reads);
    EACH(read,reads) {
        EACH(persist,component->persist) if(producer_eq(persist->name,*read))
            return (*error=format("persisted `{}` needs restoration proof",persist->name),false);
        EACH(mutation,component->mutations) if(producer_eq(mutation->name,*read))
            return (*error=format("mutation `{}` receives external replies",mutation->name),false);
    }
    struct property_cert_linear_state boot;struct property_cert_linear_env old;
    if(!producer_boot(component,&boot,&old,budget,error))return false;
    struct slice ob=format("{}::boot",name);
    if(!producer_goal(&boot,goal,&old,ob,ir,claim,limit,version,budget,certs,error))return false;
    EACH(action,component->actions) {
        struct slice prefix=format("{}::{}",name,action->name);
        if(!producer_run_action(action,component,capabilities,goal,goal,prefix,ir,claim,limit,version,budget,certs,error))
            return false;
    }
    return true;
}
static struct property_cert_linear_verdict producer_run(
    const struct ast_component *component,const struct property_decl *property,struct slice_list capabilities,
    struct slice ir_digest,struct slice claim_digest,uint64_t step_limit,uint32_t checker_version) {
    struct property_cert_linear_verdict verdict={.kind=PROPERTY_CERT_LINEAR_UNKNOWN};
    struct property_cert_linear_budget budget={.remaining=step_limit};
    if(!component||!property||!step_limit||!ir_digest.length||!claim_digest.length) {
        verdict.reason=TEXT("invalid certificate header");return verdict;
    }
    EACH(line,property->lines) {
        struct slice error={};bool ok=false;
        if(line->form.kind!=PROPERTY_FORM_EXPR) error=TEXT("legacy form checked via obsEq walk");
        else if(property->kind.kind==PROPERTY_KIND_ALWAYS)
            ok=producer_always(component,&line->form.expr,capabilities,property->name,ir_digest,claim_digest,
                               step_limit,checker_version,&budget,&verdict.certificates,&error);
        else if(property->kind.kind==PROPERTY_KIND_AFTER) {
            const struct ast_action *action=nullptr;
            EACH(candidate,component->actions) if(producer_eq(candidate->name,property->kind.after)){action=candidate;break;}
            if(!action)error=format("unknown action `{}`",property->kind.after);
            else {
                struct slice prefix=format("{}::{}",property->name,property->kind.after);
                ok=producer_run_action(action,component,capabilities,nullptr,&line->form.expr,prefix,ir_digest,claim_digest,
                                       step_limit,checker_version,&budget,&verdict.certificates,&error);
            }
        } else error=TEXT("property kind requires walk or frame");
        if(!ok) {
            verdict.kind=PROPERTY_CERT_LINEAR_UNKNOWN;
            verdict.reason=error.length?error:TEXT("requires undischarged");
            verdict.visited=budget.visited;verdict.steps_used=step_limit-budget.remaining;
            return verdict;
        }
    }
    verdict.kind=PROPERTY_CERT_LINEAR_CHECKED;verdict.visited=budget.visited;
    verdict.steps_used=step_limit-budget.remaining;return verdict;
}

bool properties_cert_linear_identity(const struct ast_component *component,const struct property_decl *property,
                                     struct slice *ir_digest,struct slice *claim_digest) {
    if(!component||!property||!ir_digest||!claim_digest)return false;
    struct builder ir={},claim={};
    ast_component_debug(&ir,component);
    property_decl_debug(&claim,property);
    struct u8_x32 ir_hash=sha256(built(&ir)),claim_hash=sha256(built(&claim));
    *ir_digest=hex_text(ir_hash.at,sizeof ir_hash.at);
    *claim_digest=hex_text(claim_hash.at,sizeof claim_hash.at);
    return true;
}

static bool producer_expr_calls(const struct expr *expr,struct slice name) {
    if(expr->kind==EXPR_IDENT&&producer_eq(expr->ident.name,name))return true;
    if(expr->kind==EXPR_CALL&&producer_eq(expr->call.name,name))return true;
    struct expr_ref_list children=expr_operands(expr);
    EACH(child,children)if(producer_expr_calls(*child,name))return true;
    return false;
}
static bool producer_stmts_call(struct stmt_list stmts,struct slice name) {
    EACH(stmt,stmts) switch(stmt->kind) {
    case STMT_CALL:
        if(producer_eq(stmt->call.action,name)||producer_stmts_call(stmt->call.body,name))return true;
        break;
    case STMT_COMMAND: if(producer_eq(stmt->command.name,name))return true;break;
    case STMT_IF:
        if(producer_stmts_call(stmt->if_.then,name)||producer_stmts_call(stmt->if_.otherwise,name))return true;
        break;
    case STMT_MATCH:
        if(producer_stmts_call(stmt->match.some.second,name)||producer_stmts_call(stmt->match.none,name))return true;
        break;
    case STMT_MATCH_ARMS:
        EACH(arm,stmt->match_arms.arms)if(producer_stmts_call(arm->body,name))return true;
        break;
    default:break;
    }
    return false;
}
struct producer_requires_context {
    const struct ast_action *target;
    const struct property_cert_linear_env *old;
    bool found;
};
static void producer_replace_binding(struct property_cert_linear_binding_list *list,struct slice name,
                                     struct property_cert_linear_value value) {
    for(uint32_t i=0;i<list->count;i++)if(producer_eq(list->at[i].name,name)){list->at[i].value=value;return;}
    PUSH(list,((struct property_cert_linear_binding){name,value}));
}
static bool producer_requires_hook(void *context,const struct property_cert_linear_state *current,
                                   struct slice name,struct expr_list args,
                                   struct property_cert_linear_budget *budget) {
    struct producer_requires_context *cx=context;
    if(!producer_eq(name,cx->target->name))return true;
    cx->found=true;
    struct property_cert_linear_state called = properties_cert_linear_fork(current);
    for(uint32_t i=0;i<cx->target->params.count&&i<args.count;i++) {
        struct property_cert_linear_value value;struct slice error={};
        if(!properties_cert_linear_eval(&called,&args.at[i],cx->old,budget,&value,&error))return false;
        producer_replace_binding(&called.slots,cx->target->params.at[i].name,value);
    }
    struct property_cert_linear_certificate_list checked={};
    EACH(requirement,cx->target->requires) {
        struct slice error={};
        if(!producer_goal(&called,&requirement->expr,cx->old,TEXT("req"),TEXT("req"),TEXT("req"),
                          PRODUCER_MAX_CERT_STEPS,1,budget,&checked,&error))return false;
    }
    return true;
}
bool properties_cert_linear_requires_discharged(const struct ast_component *component,
                                                const struct ast_action *action) {
    if(!component||!action)return false;
    if(!action->requires.count)return true;
    struct ast_node_ref_list nodes=ast_node_walk(component->view);
    EACH(node,nodes)if((*node)->kind==AST_NODE_ELEMENT)
        EACH(attr,(*node)->element.attrs)
            if(producer_expr_calls(&attr->value,action->name))return false;
    EACH(task,component->tasks)if(producer_eq(task->timer.second,action->name))return false;
    EACH(tool,component->tools)if(producer_eq(tool->action.first,action->name))return false;
    EACH(mutation,component->mutations) {
        if((mutation->then.some&&producer_eq(mutation->then.value.first,action->name))
           ||(mutation->failed.some&&producer_eq(mutation->failed.value.first,action->name)))return false;
    }
    struct property_cert_linear_budget budget={.remaining=PRODUCER_MAX_CERT_STEPS};
    bool found=false;
    EACH(caller,component->actions)if(producer_stmts_call(caller->body,action->name)) {
        struct property_cert_linear_state state;struct property_cert_linear_env old;struct slice error={};
        if(!properties_cert_linear_pre_state(component,caller,(struct slice_list){},&state,&old,&error))return false;
        struct producer_requires_context cx={.target=action,.old=&old};
        struct property_cert_linear_state_list posts={};
        if(!properties_cert_linear_exec(&state,caller->body,&old,&budget,producer_requires_hook,&cx,&posts,&error))
            return false;
        found|=cx.found;
    }
    return found;
}

struct property_cert_linear_session properties_cert_linear_session_new(void) {
    return properties_cert_linear_session_with_step_limit(PRODUCER_MAX_CERT_STEPS);
}
struct property_cert_linear_session properties_cert_linear_session_with_step_limit(uint64_t limit) {
    return (struct property_cert_linear_session){.step_limit=limit};
}
struct property_cert_linear_verdict properties_cert_linear_certify(
    struct property_cert_linear_session *session,const struct ast_component *component,
    const struct property_decl *property,struct slice_list capabilities) {
    if(!session)return (struct property_cert_linear_verdict){.kind=PROPERTY_CERT_LINEAR_UNKNOWN,
        .reason=TEXT("missing certificate session")};
    struct slice ir={},claim={};
    if(!properties_cert_linear_identity(component,property,&ir,&claim))
        return (struct property_cert_linear_verdict){.kind=PROPERTY_CERT_LINEAR_UNKNOWN,
            .reason=TEXT("invalid certificate identity input")};
    EACH(entry,session->cache)
        if(entry->step_limit==session->step_limit&&entry->checker_version==PRODUCER_CHECKER_VERSION
           &&producer_eq(entry->ir_digest,ir)&&producer_eq(entry->claim_digest,claim)) {
            struct property_cert_linear_verdict hit=entry->verdict;
            hit.visited=0;hit.steps_used=0;hit.cached=true;
            return hit;
        }
    struct property_cert_linear_verdict verdict=producer_run(component,property,capabilities,ir,claim,
                                                              session->step_limit,PRODUCER_CHECKER_VERSION);
    PUSH(&session->cache,((struct property_cert_linear_cache_entry){
        .ir_digest=ir,.claim_digest=claim,.step_limit=session->step_limit,
        .checker_version=PRODUCER_CHECKER_VERSION,.verdict=verdict}));
    return verdict;
}
struct property_cert_linear_verdict properties_cert_linear_certify_property(
    const struct ast_component *component,const struct property_decl *property,
    struct slice_list capabilities) {
    struct property_cert_linear_session session=properties_cert_linear_session_new();
    return properties_cert_linear_certify(&session,component,property,capabilities);
}
