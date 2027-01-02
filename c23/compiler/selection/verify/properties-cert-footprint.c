// contract/analyze/src/footprint.rs; traversal scratch and witnesses use the session arena.
#include "properties-cert-footprint.h"

struct footprint_walk {
    const struct property_footprint_input *input;
    struct slice_list active;
    struct slice_list chain;
    struct property_frame_result *out;
};
static const struct property_footprint_action *footprint_find(const struct property_footprint_input *in,
                                                               struct slice name) {
    EACH(a,in->actions) if(slice_equal(a->name,name)) return a;
    return nullptr;
}
static bool footprint_contains(const struct slice_list *v, struct slice name) {
    EACH(x,*v) if(slice_equal(*x,name)) return true;
    return false;
}
static struct slice footprint_chain_text(const struct slice_list *chain) {
    struct slice text={};
    EACH (part,*chain) text=text.length?format("{} -> {}",text,*part):*part;
    return text;
}
static void footprint_write(struct footprint_walk *w, struct slice slot) {
    for(uint32_t i=0;i<w->out->writes.count;i++) if(slice_equal(w->out->writes.at[i].slot,slot))return;
    struct property_footprint_write item={.slot=slot};
    EXTEND(&item.call_chain,w->chain);
    PUSH(&item.call_chain,format("write {}",slot));
    PUSH(&w->out->writes,item);
}
static bool footprint_action(struct footprint_walk *w, struct slice name) {
    const struct property_footprint_action *act=footprint_find(w->input,name);
    if(!act) { w->out->reason=format("unknown action `{}`",name); return false; }
    if(footprint_contains(&w->active,name)) {
        w->out->reason=format("call/send cycle through `{}` via {}",name,footprint_chain_text(&w->chain));
        return false;
    }
    PUSH(&w->active,name);
    PUSH(&w->chain,name);
    EACH(op,act->operations) {
        w->out->visited++;
        if(op->kind==PROPERTY_FP_WRITE || op->kind==PROPERTY_FP_SEND)
            footprint_write(w,op->target);
        else if(op->kind==PROPERTY_FP_CALL) {
            if(!footprint_action(w,op->target)) { w->chain.count--; w->active.count--; return false; }
        } else { w->out->reason=TEXT("unknown footprint operation"); w->chain.count--; w->active.count--; return false; }
    }
    w->chain.count--;
    w->active.count--;
    return true;
}
bool properties_cert_frame(const struct property_footprint_input *in, struct property_kind kind,
                           struct slice action, struct slice_list allowed, struct property_frame_result *out) {
    *out=(struct property_frame_result){};
    struct footprint_walk w={.input=in,.out=out};
    if (!in->action_graph_complete) {
        out->reason=TEXT("transitive action-effect graph is incomplete");
        return true;
    }
    if(kind.kind==PROPERTY_KIND_AFTER) {
        if(!footprint_action(&w,action.length?action:kind.after)) return true;
    } else if(kind.kind==PROPERTY_KIND_CLOCK) {
        if (!in->clock_graph_complete) {
            out->reason=TEXT("clock task/continuation effect graph is incomplete");
            return true;
        }
        PUSH(&w.chain,TEXT("clock"));
        EACH(root,in->clock_roots) if(!footprint_action(&w,*root)) return true;
    } else { out->reason=TEXT("`only writes` requires `after <action>` or `after clock`"); return true; }
    EACH(write,out->writes) if(!footprint_contains(&allowed,write->slot)) {
        out->reason=format("static footprint writes `{}` outside allowlist via {}",write->slot,footprint_chain_text(&write->call_chain));
        out->offending_slot=write->slot;
        return true;
    }
    out->checked=true;
    return true;
}

bool properties_cert_frame_certificate(
    const struct property_footprint_input *in, struct property_kind kind, struct slice action,
    struct slice_list allowed, struct slice obligation, struct slice ir_digest,
    struct slice claim_digest, uint64_t step_limit, struct property_certificate *certificate,
    struct property_cert_validated *validated, struct slice *error) {
    struct property_frame_result frame = {};
    if (!properties_cert_frame(in, kind, action, allowed, &frame))
        return false;
    if (!frame.checked) {
        if (error) *error = frame.reason;
        return false;
    }
    struct slice_list writes = {};
    EACH (write, frame.writes) PUSH(&writes, write->slot);
    *certificate = (struct property_certificate){
        .obligation = obligation,
        .ir_digest = ir_digest,
        .claim_digest = claim_digest,
        .step_limit = step_limit,
        .checker_version = 1,
        .root = {
            .kind = PROPERTY_CERT_FRAME_ONLY_WRITES,
            .frame = {.allowed = allowed, .writes = writes},
        },
    };
    return properties_cert_validate(certificate, validated, error);
}

static bool footprint_has(const struct slice_list *items, struct slice value) {
    EACH (item, *items) if (slice_equal(*item, value)) return true;
    return false;
}
static void footprint_add(struct slice_list *items, struct slice value) {
    if (value.length && !footprint_has(items, value)) PUSH(items, value);
}
static struct slice footprint_before_hash(struct slice value) {
    for (size_t i = 0; i < value.length; i++)
        if (value.at[i] == '#') return (struct slice){value.at, i};
    return value;
}
static const struct ast_action *footprint_action_find(const struct ast_component *component,
                                                       struct slice name) {
    EACH (action, component->actions) if (slice_equal(action->name, name)) return action;
    return nullptr;
}
static const struct mutation_decl *footprint_mutation_find(const struct ast_component *component,
                                                            struct slice name) {
    EACH (mutation, component->mutations) if (slice_equal(mutation->name, name)) return mutation;
    return nullptr;
}
static void footprint_nav_expr(const struct expr *expr, struct slice_list *verbs) {
    static const char *const names[] = {"go", "push", "pop", "back", "open", "replace", "select"};
    if (expr->kind == EXPR_CALL) {
        for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
            if (slice_is(expr->call.name, names[i])) footprint_add(verbs, expr->call.name);
    }
    struct expr_ref_list children = expr_operands(expr);
    EACH (child, children) footprint_nav_expr(*child, verbs);
}
static void footprint_action_run(const struct ast_component *, const struct ast_action *,
                                 struct slice_list *, struct slice_list *,
                                 struct property_action_footprint *);
static void footprint_action_stmts(const struct ast_component *component,
                                   const struct stmt_list *statements,
                                   struct slice_list *active, struct slice_list *chain,
                                   struct property_action_footprint *out) {
    EACH (statement, *statements) {
        out->visited++;
        switch (statement->kind) {
        case STMT_ASSIGN: {
            footprint_nav_expr(&statement->assign.expr, &out->nav_verbs);
            struct property_footprint_write write = {.slot = statement->assign.target};
            EXTEND(&write.call_chain, *chain);
            PUSH(&write.call_chain, format("write {}", statement->assign.target));
            bool present = false;
            EACH (prior, out->writes) present |= slice_equal(prior->slot, write.slot);
            if (!present) PUSH(&out->writes, write);
            break;
        }
        case STMT_SEND: {
            struct property_footprint_write write = {.slot = statement->send.target};
            EXTEND(&write.call_chain, *chain);
            PUSH(&write.call_chain, format("send {}", statement->send.target));
            bool present = false;
            EACH (prior, out->writes) present |= slice_equal(prior->slot, write.slot);
            if (!present) PUSH(&out->writes, write);
            const struct mutation_decl *mutation = footprint_mutation_find(component, statement->send.target);
            if (!mutation) {
                footprint_add(&out->unresolved,
                              format("unresolved mutation `{}` in {}",statement->send.target,
                                     footprint_chain_text(chain)));
            } else {
                struct slice continuations[2] = {};
                uint32_t count = 0;
                if (mutation->then.some) continuations[count++] = mutation->then.value.first;
                if (mutation->failed.some) continuations[count++] = mutation->failed.value.first;
                for (uint32_t i = 0; i < count; i++) {
                    const struct ast_action *callee = footprint_action_find(component, continuations[i]);
                    if (!callee) {
                        footprint_add(&out->unresolved,
                                      format("unresolved continuation `{}` in {}",
                                             continuations[i],footprint_chain_text(chain)));
                        continue;
                    }
                    PUSH(chain, format("then {}", continuations[i]));
                    footprint_action_run(component, callee, active, chain, out);
                    chain->count--;
                }
            }
            break;
        }
        case STMT_COMMAND: {
            const struct ast_action *callee = footprint_action_find(component, statement->command.name);
            if (callee) {
                PUSH(chain, statement->command.name);
                footprint_action_run(component, callee, active, chain, out);
                chain->count--;
            } else footprint_add(&out->capabilities, statement->command.name);
            break;
        }
        case STMT_CALL: {
            PUSH(chain, statement->call.action);
            if (statement->call.body.count)
                footprint_action_stmts(component, &statement->call.body, active, chain, out);
            else {
                const struct ast_action *callee = footprint_action_find(component, statement->call.action);
                if (callee) footprint_action_run(component, callee, active, chain, out);
                else footprint_add(&out->unresolved,
                                   format("unresolved action `{}` in {}",
                                          statement->call.action,footprint_chain_text(chain)));
            }
            chain->count--;
            break;
        }
        case STMT_IF:
            footprint_action_stmts(component, &statement->if_.then, active, chain, out);
            footprint_action_stmts(component, &statement->if_.otherwise, active, chain, out);
            break;
        case STMT_MATCH:
            footprint_action_stmts(component, &statement->match.some.second, active, chain, out);
            footprint_action_stmts(component, &statement->match.none, active, chain, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, statement->match_arms.arms)
                footprint_action_stmts(component, &arm->body, active, chain, out);
            break;
        case STMT_LET: case STMT_REFRESH: case STMT_MORE: case STMT_RETRY:
            break;
        }
    }
}
static void footprint_action_run(const struct ast_component *component,
                                 const struct ast_action *action, struct slice_list *active,
                                 struct slice_list *chain, struct property_action_footprint *out) {
    if (footprint_has(active, action->name)) {
        footprint_add(&out->unresolved, format("call/send cycle through `{}` via {}",
                                                action->name, footprint_chain_text(chain)));
        return;
    }
    PUSH(active, action->name);
    footprint_action_stmts(component, &action->body, active, chain, out);
    active->count--;
}
static struct property_action_footprint footprint_action_ast(const struct ast_component *component,
                                                              const struct ast_action *action) {
    struct property_action_footprint out = {.name = action->name};
    struct slice_list active = {}, chain = {};
    PUSH(&chain, action->name);
    footprint_action_run(component, action, &active, &chain, &out);
    return out;
}
static struct property_action_footprint footprint_clock(const struct ast_component *root) {
    struct property_action_footprint out = {.name = TEXT("clock")};
    struct slice_list active = {}, chain = {};
    EACH (task, root->tasks) {
        const struct ast_action *action = footprint_action_find(root, task->timer.second);
        if (!action) {
            footprint_add(&out.unresolved,
                          format("unresolved task action `{}` for `{}`",
                                 task->timer.second,task->name));
            continue;
        }
        PUSH(&chain, TEXT("clock"));
        PUSH(&chain, format("task {}", task->name));
        PUSH(&chain, action->name);
        footprint_action_run(root, action, &active, &chain, &out);
        chain.count = 0;
    }
    EACH (sequence, root->sequences) if (sequence->ended.some) {
        const struct ast_action *action = footprint_action_find(root, sequence->ended.value.first);
        if (!action) {
            footprint_add(&out.unresolved,
                          format("unresolved sequence-ended action `{}` for `{}`",
                                 sequence->ended.value.first,sequence->name));
            continue;
        }
        PUSH(&chain, TEXT("clock"));
        PUSH(&chain, format("sequence {} ended", sequence->name));
        PUSH(&chain, action->name);
        footprint_action_run(root, action, &active, &chain, &out);
        chain.count = 0;
    }
    EACH (mutation, root->mutations) {
        if (mutation->mode == AST_MUTATION_MODE_QUEUE) {
            struct property_footprint_write write = {.slot = mutation->name};
            PUSH(&write.call_chain, TEXT("clock"));
            PUSH(&write.call_chain, format("queue drain {}", mutation->name));
            bool present = false;
            EACH (prior, out.writes) present |= slice_equal(prior->slot, write.slot);
            if (!present) PUSH(&out.writes, write);
        }
        struct slice continuations[2] = {};
        uint32_t count = 0;
        if (mutation->then.some) continuations[count++] = mutation->then.value.first;
        if (mutation->failed.some) continuations[count++] = mutation->failed.value.first;
        for (uint32_t i = 0; i < count; i++) {
            const struct ast_action *action = footprint_action_find(root, continuations[i]);
            if (!action) {
                footprint_add(&out.unresolved,
                              format("unresolved clock continuation `{}` for mutation `{}`",
                                     continuations[i],mutation->name));
                continue;
            }
            PUSH(&chain, TEXT("clock"));
            PUSH(&chain, format("mutation {} then", mutation->name));
            PUSH(&chain, action->name);
            footprint_action_run(root, action, &active, &chain, &out);
            chain.count = 0;
        }
    }
    return out;
}

static bool footprint_root_has_slot(const struct ast_component *root, struct slice name) {
    EACH (state, root->states) if (slice_equal(state->name, name)) return true;
    EACH (mutation, root->mutations) if (slice_equal(mutation->name, name)) return true;
    return false;
}
static const struct ast_binding *footprint_derive_find(const struct ast_component *root,
                                                        struct slice name) {
    EACH (derive, root->derives) if (slice_equal(derive->name, name)) return derive;
    return nullptr;
}
static void footprint_expr_reads(const struct ast_component *root, const struct expr *expr,
                                 const struct slice_list *bound, struct slice_list *seen_derives,
                                 struct slice_list *out) {
    if (expr->kind == EXPR_IDENT) {
        if (footprint_has(bound, expr->ident.name)) return;
        if (footprint_root_has_slot(root, expr->ident.name)) {
            footprint_add(out, expr->ident.name);
            return;
        }
        if (!footprint_has(seen_derives, expr->ident.name)) {
            const struct ast_binding *derive = footprint_derive_find(root, expr->ident.name);
            if (derive) {
                footprint_add(seen_derives, expr->ident.name);
                struct slice_list no_bindings = {};
                footprint_expr_reads(root, &derive->expr, &no_bindings, seen_derives, out);
            }
        }
        return;
    }
    struct expr_ref_binds_pair_list children = expr_scoped_operands(expr);
    EACH (child, children) {
        if (!child->second.names.count && !child->second.index.some) {
            footprint_expr_reads(root, child->first, bound, seen_derives, out);
        } else {
            struct slice_list scoped = {};
            EXTEND(&scoped, *bound);
            EXTEND(&scoped, child->second.names);
            if (child->second.index.some) footprint_add(&scoped, child->second.index.value);
            footprint_expr_reads(root, child->first, &scoped, seen_derives, out);
        }
    }
}
void properties_cert_expr_read_slots(const struct ast_component *root, const struct expr *expr,
                                     struct slice_list *out) {
    struct slice_list seen_derives = {}, bound = {};
    footprint_expr_reads(root, expr, &bound, &seen_derives, out);
}

static bool footprint_is_owned(const struct property_effect_footprint *fp, struct slice name) {
    return footprint_has(&fp->owned_slots, name);
}
static bool footprint_is_prop_or_inject(const struct ast_component *component, struct slice name) {
    EACH (prop, component->props) if (slice_equal(prop->name, name)) return true;
    EACH (inject, component->injects) if (slice_equal(inject->name, name)) return true;
    return false;
}
static bool footprint_is_focus_command(struct slice name) {
    static const char *const commands[] = {"focus", "blur", "showModal", "closeModal", "openPopover", "closePopover"};
    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++)
        if (slice_is(name, commands[i])) return true;
    return false;
}
static void footprint_effect_expr(const struct ast_component *component, const struct expr *expr,
                                  struct property_effect_footprint *fp, struct slice_list *reads,
                                  struct slice_list *seen_derives) {
    if (expr->kind == EXPR_IDENT) {
        struct slice name = expr->ident.name;
        if (footprint_is_owned(fp, name)) footprint_add(reads, name);
        else if (footprint_is_prop_or_inject(component, name)) footprint_add(&fp->read_shared, name);
        else if (!footprint_has(seen_derives, name)) {
            const struct ast_binding *derive = footprint_derive_find(component, name);
            if (derive) {
                footprint_add(seen_derives, name);
                footprint_effect_expr(component, &derive->expr, fp, reads, seen_derives);
            }
        }
        return;
    }
    if (expr->kind == EXPR_CALL) {
        if (slice_is(expr->call.name, "performanceNow") || slice_is(expr->call.name, "exactTime"))
            fp->reads_clock = true;
        static const char *const nav[] = {"go", "push", "pop", "back", "open", "replace", "select"};
        for (size_t i = 0; i < sizeof nav / sizeof nav[0]; i++)
            if (slice_is(expr->call.name, nav[i])) footprint_add(&fp->nav_verbs, expr->call.name);
    }
    struct expr_ref_list children = expr_operands(expr);
    EACH (child, children) footprint_effect_expr(component, *child, fp, reads, seen_derives);
}
static void footprint_effect_stmts(const struct ast_component *component,
                                   const struct stmt_list *statements,
                                   struct property_effect_footprint *fp,
                                   struct slice_list *seen_derives) {
    struct slice_list dummy = {};
    EACH (statement, *statements) switch (statement->kind) {
    case STMT_ASSIGN: footprint_effect_expr(component,&statement->assign.expr,fp,&dummy,seen_derives); break;
    case STMT_LET: footprint_effect_expr(component,&statement->let.expr,fp,&dummy,seen_derives); break;
    case STMT_SEND:
        footprint_add(&fp->mutations,statement->send.target);
        footprint_add(&fp->sources,statement->send.source);
        {
            const struct mutation_decl *mutation =
                footprint_mutation_find(component, statement->send.target);
            if (mutation && mutation->mode == AST_MUTATION_MODE_QUEUE)
                fp->uses_shared_queue = true;
        }
        EACH (arg,statement->send.args) footprint_effect_expr(component,arg,fp,&dummy,seen_derives);
        if(statement->send.key.some) footprint_effect_expr(component,&statement->send.key.value,fp,&dummy,seen_derives);
        break;
    case STMT_COMMAND:
        if(footprint_is_focus_command(statement->command.name)) fp->touches_focus=true;
        EACH (arg,statement->command.args) footprint_effect_expr(component,arg,fp,&dummy,seen_derives);
        break;
    case STMT_CALL:
        EACH (arg,statement->call.args) footprint_effect_expr(component,arg,fp,&dummy,seen_derives);
        footprint_effect_stmts(component,&statement->call.body,fp,seen_derives);
        break;
    case STMT_IF:
        footprint_effect_expr(component,&statement->if_.cond,fp,&dummy,seen_derives);
        footprint_effect_stmts(component,&statement->if_.then,fp,seen_derives);
        footprint_effect_stmts(component,&statement->if_.otherwise,fp,seen_derives);
        break;
    case STMT_MATCH:
        footprint_effect_expr(component,&statement->match.subject,fp,&dummy,seen_derives);
        footprint_effect_stmts(component,&statement->match.some.second,fp,seen_derives);
        footprint_effect_stmts(component,&statement->match.none,fp,seen_derives);
        break;
    case STMT_MATCH_ARMS:
        footprint_effect_expr(component,&statement->match_arms.subject,fp,&dummy,seen_derives);
        if(statement->match_arms.outcome&&statement->match_arms.outcome->gate)
            footprint_effect_expr(component,statement->match_arms.outcome->gate,fp,&dummy,seen_derives);
        EACH (arm,statement->match_arms.arms) footprint_effect_stmts(component,&arm->body,fp,seen_derives);
        break;
    case STMT_REFRESH: case STMT_MORE: case STMT_RETRY: break;
    }
}
static void footprint_effect_node(const struct ast_component *component,
                                  const struct ast_node *node,
                                  struct property_effect_footprint *fp,
                                  struct slice_list *view_reads,
                                  struct slice_list *seen_derives) {
    struct slice_list dummy = {};
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        EACH (expr,node->element.positional) footprint_effect_expr(component,expr,fp,view_reads,seen_derives);
        EACH (attr,node->element.attrs) footprint_effect_expr(component,&attr->value,fp,view_reads,seen_derives);
        EACH (child,node->element.children) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_USE:
        EACH (arg,node->use.args) footprint_effect_expr(component,&arg->value,fp,view_reads,seen_derives);
        EACH (child,node->use.children) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_CHILDREN: case AST_NODE_EMPTY: case AST_NODE_HOLE: case AST_NODE_SLOT: break;
    case AST_NODE_WHEN:
        footprint_effect_expr(component,&node->when.cond,fp,view_reads,seen_derives);
        EACH (child,node->when.then) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        EACH (child,node->when.otherwise) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_EACH:
        footprint_effect_expr(component,&node->each.list,fp,view_reads,seen_derives);
        footprint_effect_expr(component,&node->each.key,fp,view_reads,seen_derives);
        EACH (child,node->each.body) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_MATCH:
        footprint_effect_expr(component,&node->match.subject,fp,view_reads,seen_derives);
        EACH (child,node->match.some.second) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        EACH (child,node->match.none) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_MATCH_ARMS:
        footprint_effect_expr(component,&node->match_arms.subject,fp,view_reads,seen_derives);
        if(node->match_arms.outcome&&node->match_arms.outcome->gate)
            footprint_effect_expr(component,node->match_arms.outcome->gate,fp,view_reads,seen_derives);
        EACH (arm,node->match_arms.arms) EACH (child,arm->body)
            footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_LET:
        footprint_effect_expr(component,&node->let.value,fp,view_reads,seen_derives);
        EACH (child,node->let.body) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_WITH_STYLE:
        EACH (attr,node->with_style.attrs) footprint_effect_expr(component,&attr->value,fp,view_reads,seen_derives);
        EACH (child,node->with_style.body) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    case AST_NODE_SECTION:
        EACH (attr,node->section.attrs) footprint_effect_expr(component,&attr->value,fp,view_reads,seen_derives);
        if(node->section.when.some) footprint_effect_expr(component,&node->section.when.value,fp,view_reads,seen_derives);
        EACH (child,node->section.body) footprint_effect_node(component,child,fp,view_reads,seen_derives);
        break;
    }
    (void)dummy;
}
static struct property_effect_footprint footprint_component(const struct ast_component *component) {
    struct property_effect_footprint fp = {};
    EACH (state,component->states) footprint_add(&fp.owned_slots,state->name);
    EACH (mutation,component->mutations) {
        footprint_add(&fp.owned_slots,mutation->name);
        footprint_add(&fp.mutations,mutation->name);
    }
    EACH (resource,component->resources) {
        footprint_add(&fp.sources,resource->source);
        if(slice_is(resource->source,"exactTime")) fp.reads_clock=true;
    }
    fp.arms_timer=component->tasks.count!=0;
    struct slice_list view_reads={}, seen_derives={};
    EACH (node,component->view) footprint_effect_node(component,node,&fp,&view_reads,&seen_derives);
    EACH (derive,component->derives) {
        struct slice_list dummy={};
        footprint_effect_expr(component,&derive->expr,&fp,&dummy,&seen_derives);
    }
    struct slice_list written_any={};
    EACH (action,component->actions) {
        struct property_action_footprint action_fp=footprint_action_ast(component,action);
        EACH (write,action_fp.writes) {
            footprint_add(&written_any,write->slot);
            if(!footprint_is_owned(&fp,write->slot)) footprint_add(&fp.write_shared,write->slot);
        }
        EACH (cap,action_fp.capabilities) {
            if(footprint_is_focus_command(*cap)) fp.touches_focus=true;
            footprint_add(&fp.capabilities,*cap);
        }
        EACH (verb,action_fp.nav_verbs) footprint_add(&fp.nav_verbs,*verb);
        footprint_effect_stmts(component,&action->body,&fp,&seen_derives);
    }
    EACH (written,written_any) if(footprint_has(&view_reads,*written)) fp.touches_layout_visible=true;
    return fp;
}

bool properties_cert_compute_footprints(const struct ast_file *file, const struct expanded *expanded,
                                        struct property_program_footprints *out) {
    *out = (struct property_program_footprints){};
    EACH (component,file->components)
        PUSH(&out->components,((struct property_component_footprint){component->name,footprint_component(component)}));
    out->root=footprint_component(&expanded->root);
    EACH (action,expanded->root.actions)
        PUSH(&out->actions,footprint_action_ast(&expanded->root,action));
    out->clock=footprint_clock(&expanded->root);
    return true;
}
struct property_locality properties_cert_check_locality(
    const struct property_program_footprints *footprints, struct slice_list read_slots) {
    if(!read_slots.count) return (struct property_locality){PROPERTY_LOCALITY_WHOLE_PROGRAM,{},TEXT("property reads no component-owned slot")};
    struct slice_list matches={};
    EACH (component,footprints->components) {
        bool subset=true;
        EACH (slot,read_slots) subset &= footprint_has(&component->effects.owned_slots,*slot);
        if(subset&&!component->effects.read_shared.count&&!component->effects.write_shared.count)
            footprint_add(&matches,component->name);
    }
    if(matches.count==1) return (struct property_locality){PROPERTY_LOCALITY_COMPONENT,matches.at[0],{}};
    if(!matches.count) return (struct property_locality){PROPERTY_LOCALITY_WHOLE_PROGRAM,{},format("property read cone spans multiple components or shared state ({} slot(s))",(uint64_t)read_slots.count)};
    return (struct property_locality){PROPERTY_LOCALITY_WHOLE_PROGRAM,{},format("multiple isolated components match property slots ({} components)",(uint64_t)matches.count)};
}
struct property_only_writes_result properties_cert_check_only_writes(
    const struct property_program_footprints *footprints, struct property_kind kind,
    struct slice action, struct slice_list allowed) {
    struct property_only_writes_result out={};
    const struct property_action_footprint *fp=nullptr;
    if(kind.kind==PROPERTY_KIND_AFTER) {
        struct slice wanted=action.length?action:kind.after;
        EACH (candidate,footprints->actions) if(slice_equal(candidate->name,wanted)) { fp=candidate; break; }
        if(!fp) { out.reason=format("unknown action `{}` in frame check",wanted); return out; }
    } else if(kind.kind==PROPERTY_KIND_CLOCK) fp=&footprints->clock;
    else { out.reason=TEXT("`only writes` requires `after <action>` or `after clock`"); return out; }
    if(fp->unresolved.count) { out.reason=fp->unresolved.at[0]; return out; }
    out.visited=fp->visited;
    EACH (write,fp->writes) {
        if(!footprint_has(&allowed,write->slot)) {
            out.reason=format("static footprint writes `{}` outside allowlist via {}",write->slot,footprint_chain_text(&write->call_chain));
            out.offending_slot=write->slot;
            return out;
        }
        footprint_add(&out.writes,write->slot);
    }
    out.checked=true;
    return out;
}
bool properties_cert_frame_ast_certificate(
    const struct ast_file *file, const struct expanded *expanded, struct property_kind kind,
    struct slice action, struct slice_list allowed, struct slice obligation, struct slice ir_digest,
    struct slice claim_digest, uint64_t step_limit, struct property_certificate *certificate,
    struct property_cert_validated *validated, struct slice *error) {
    struct property_program_footprints footprints={};
    if(!properties_cert_compute_footprints(file,expanded,&footprints)) {
        if(error)*error=TEXT("could not compute property footprints");
        return false;
    }
    struct property_only_writes_result frame=properties_cert_check_only_writes(&footprints,kind,action,allowed);
    if(!frame.checked) { if(error)*error=frame.reason; return false; }
    struct property_cert_node root={.kind=PROPERTY_CERT_FRAME_ONLY_WRITES,
        .frame={.allowed=allowed,.writes=frame.writes}};
    *certificate=(struct property_certificate){.obligation=obligation,.ir_digest=ir_digest,
        .claim_digest=claim_digest,.step_limit=step_limit,.checker_version=1,.root=root};
    return properties_cert_validate(certificate,validated,error);
}
