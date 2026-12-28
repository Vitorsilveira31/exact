// An action prop captures a prefix of arguments in the declaring scope.
// Keep their expressions until the consumer supplies the remaining args.
typedef struct { Action *action; int count; char *args; } ActionCall;
static ActionCall callbacks[MAX_LINES];
static int callback_count;
static Expr callback_value(ActionCall call) {
    if (callback_count==MAX_LINES) fail("too many callbacks");
    callbacks[callback_count]=call;
    return (Expr){CALLBACK,format("%d",callback_count++)};
}
static ActionCall callback_call(Expr value) {
    return callbacks[atoi(as(value,CALLBACK))];
}
// An action prop may describe arguments as either types or name: type.
// The names belong to the signature, not to the consumer's scope.
static void callback_signature(Action *signature) {
    if (!take("(") || take(")")) return;
    do {
        char *start=p;
        name();
        if (!take(":")) p=start;
        if (signature->count==MAX_ARGS) fail("too many callback parameters");
        int n=signature->count++;
        signature->params[n]="";
        signature->types[n]=type();
        if (take("?")) signature->types[n]|=OPTIONAL;
        if (!ctype_name(signature->types[n])) fail("unsupported callback parameter");
    } while (take(","));
    need(")");
}
// Actions receive the printed ID, with no wire conversion. The action
// boundary checks the entity, allowing either carrier for that entity.
static Expr action_value(Expr value, Type target) {
    if (same_entity(value.type,target)) value.type=target;
    return value;
}
static void action_arguments(ActionCall *call, bool direct) {
    if (take(")")) return;
    do {
        int n=call->count;
        if (n==call->action->count) fail("too many arguments to '%s'",call->action->name);
        Type t=call->action->types[n];
        char *arg=typed_argument(action_value(expression(0),t),t).code;
        // Validate only values crossing the host event boundary.
        if (direct && t==NUMBER) arg=format("slot_number(%s)",arg);
        call->args=format("%s%s%s",call->args,n?",":"",arg);
        ++call->count;
    } while (take(","));
    need(")");
}

static Action *current_action;
// Store declaration identities, which survive leaving a component's scope.
static struct TaskWrite { const char *name; int owner; } task_writes[MAX_LINES];
static int task_write_count;
static void task_write(const Binding *binding) {
    if (!current_action || !binding) return;
    if (task_write_count==MAX_LINES) fail("too many task inputs written");
    task_writes[task_write_count++]=(struct TaskWrite){binding->name,(int)(current_action-actions)};
}
static unsigned long long changes[MAX_LINES];
static void collect_change_inputs(void);
static bool geometry_action(void) {
    // A pure function stays outside the action even when inlined into it.
    for (int i = 0; i < function_count; ++i) if (functions[i].active) return false;
    return current_action != NULL;
}
// Call edges also tell Web which commands are reachable through callbacks.
// Keep source locations after the declaring component goes out of scope.
typedef struct { const char *file; char *name; int line, block; } CallSite;
// Each if or match arm starts a separate block. A send overlaps the sends
// in its own block, its ancestors and its descendants. Sibling blocks may
// have mutually exclusive conditions. Only propagate an unconditional
// send across a call, where the caller's guards can differ from the callee's.
static struct SendBlock { int parent; unsigned direct, below; } send_blocks[MAX_LINES+1];
static int send_block, send_block_count, action_block[MAX_LINES];
static void merge_sends(CallSite site,unsigned slots) {
    if (!slots || !site.block) return;
    unsigned overlap=send_blocks[site.block].below;
    for (int i=site.block;i;i=send_blocks[i].parent) {
        overlap|=send_blocks[i].direct;
        send_blocks[i].below|=slots;
    }
    if (overlap & slots) {
        int index=0;
        while (!(overlap & slots & (1u<<index))) ++index;
        path=site.file;
        line=site.line;
        fail("[analyze-send-twice] mutation '%s' receives two sends in one action",mutations[index].name);
    }
    send_blocks[site.block].direct|=slots;
}
static void record_send(int i) {
    task_write(lookup(mutations[i].name));
    if (!mutations[i].queue && !mutations[i].parallel)
        merge_sends((CallSite){path,mutations[i].name,line,send_block},1u<<i);
}
static struct ActionLink {
    Action *target;
    CallSite site;
    struct ActionLink *next;
} action_links[MAX_LINES];
static int link_count;
static void link_call(Action *from,Action *to,CallSite site) {
    if (!from) {
        if (web_target) to->web_reachable=true;
        return;
    }
    // Each call in an action body occupies one statement.
    if (link_count==MAX_LINES) fail("too many action calls");
    action_links[link_count]=(struct ActionLink){to,site,from->calls};
    from->calls=&action_links[link_count++];
}
static void action_link(Action *from,Action *to) {
    link_call(from,to,(CallSite){path,to->name,line,send_block});
}

// Check even actions with no event binding. Use resolved identities because
// different component instances can have actions with the same name.
static void check_action_graph(void) {
    enum { NEW, ACTIVE, DONE };
    unsigned char visit[MAX_LINES]={0};
    struct Frame { int index; struct ActionLink *next; } stack[MAX_LINES];
    for (int root=0;root<action_count;++root) {
        if (visit[root]!=NEW) continue;
        int depth=1;
        stack[0]=(struct Frame){root,actions[root].calls};
        visit[root]=ACTIVE;
        while (depth) {
            struct Frame *top=&stack[depth-1];
            struct ActionLink *call=top->next;
            if (!call) {
                visit[top->index]=DONE;
                --depth;
                continue;
            }
            int next=(int)(call->target-actions);
            if (visit[next]==ACTIVE) {
                path=call->site.file;
                line=call->site.line;
                fail("[syntax-call-cycle] calling '%s' returns to an active action",call->site.name);
            }
            if (visit[next]==DONE) {
                merge_sends(call->site,send_blocks[action_block[next]].direct);
                changes[top->index]|=changes[next];
                top->next=call->next;
                continue;
            }
            visit[next]=ACTIVE;
            stack[depth++]=(struct Frame){next,call->target->calls};
        }
    }
}

// Resolve calls before leaving the component that declared the actions.
// A macro keeps arguments evaluated against the same action snapshot.
static struct {
    CallSite site;
    Action *caller, *callee;
    int count;
    Expr args[MAX_ARGS];
} forwards[MAX_LINES];
static int forward_count;
static char *forward(char *id, bool arguments) {
    int n = forward_count++;
    if (n >= MAX_LINES) fail("too many action references");
    forwards[n].site = (CallSite){path,id,line,send_block};
    forwards[n].caller = current_action;
    if (origin.name && current_action) origin_step(WRITE_CALL,n);
    char *args = "";
    if (arguments && !take(")")) {
        do {
            int k = forwards[n].count++;
            if (k == MAX_ARGS) fail("too many arguments");
            Action *target=find_action(id);
            Expr arg = (target && k<target->count && (target->types[k]&ARRAY) && take("[]")) ?
                (Expr){target->types[k],"NULL"} : expression(0);
            forwards[n].args[k] = arg;
            args = format("%s%s%s", args, k ? "," : "", arg.code);
        } while (take(","));
        need(")");
    }
    return format("invoke%d(%s);", n, args);
}
static void resolve_calls(int first) {
    for (int j = first; j < forward_count; ++j) {
        if (forwards[j].callee) continue;
        Action *a = find_action(forwards[j].site.name);
        if (!a || a->count != forwards[j].count) fail("unresolved action %s", forwards[j].site.name);
        for (int k = 0; k < a->count; ++k) {
            Type target=a->types[k];
            as(action_value(forwards[j].args[k],target),target);
        }
        forwards[j].callee = a;
        link_call(forwards[j].caller,a,forwards[j].site);
    }
}
static int origin_bound(int path) {
    if (!path) return 0;
    WriteStep *s=&origin_steps[path];
    if (s->bound>=0) return s->bound;
    if (s->bound==-2) fail("recursive collection write path");
    s->bound=-2;
    int n=origin_bound(s->before);
    switch (s->op) {
        case WRITE_ROW: ++n; break;
        case WRITE_CALL: n+=origin_bound(forwards[s->arg].callee->write_path); break;
        case WRITE_CALLBACK: n+=origin_bound(actions[s->arg].write_path); break;
        case WRITE_CHOICE: {
            int other=origin_bound(s->arg);
            if (other>n) n=other;
            break;
        }
    }
    if (n>8) fail("lower-collection-write-limit: expected at most eight writes on one path");
    return s->bound=n;
}
static void check_web_actions(void) {
    resolve_calls(0);
    Action *work[MAX_LINES];
    int pending=0;
    for (int j=0;j<action_count;++j)
        if (actions[j].web_reachable) work[pending++]=&actions[j];
    while (pending) {
        Action *a=work[--pending];
        if (a->focus_line) {
            path=a->focus_path;
            line=a->focus_line;
            fail("[web.static-required] browser Command focus needs one element id");
        }
        for (struct ActionLink *call=a->calls;call;call=call->next) {
            if (call->target->web_reachable) continue;
            call->target->web_reachable=true;
            work[pending++]=call->target;
        }
    }
}
static void emit_calls(void) {
    resolve_calls(0);
    collect_change_inputs();
    if (link_count) check_action_graph();
    if (!forward_count && !live_list && !remote_mutations && !fieldbook && !service_count && !oracle_mutations) return;
    for (int j = 0; j < action_count; ++j) {
        Action *a = &actions[j];
        printf("static void act%d(", j);
        if (!a->count) printf("void");
        for (int k = 0; k < a->count; ++k)
            printf("%s%s", k ? "," : "", ctype_name(a->types[k]));
        puts(");");
    }
    for (int j = 0; j < forward_count; ++j)
        printf("#define invoke%d act%td\n", j, forwards[j].callee - actions);
    if (!live_list && !remote_mutations && !fieldbook && !service_count && !oracle_mutations) return;
    puts("static void complete_action(int n){switch(n){");
    for (int j = 0; j < mutation_count; ++j)
        if (then_action[j]) {
            Action *a = mutations[j].success ? &actions[mutations[j].success-1] : find_action(then_action[j]);
            if (!a || a->count) fail("expected mutation completion handler");
            printf("case %d:", j + 1);
            if (property_path) printf("pending.property_action=%td;",a-actions+1);
            printf("act%td();break;\n",a-actions);
        }
    for (int j=0;j<mutation_count;++j)
        if (mutations[j].failure)
            printf("case -%d:act%d();break;\n",j+1,mutations[j].failure-1);
    puts("}}");
}
static void body(int parent);
static void match_statement(int level) {
    // Bind a matched option to its original reads, so passing an event
    // field through some(value) cannot hide a later URL dependency.
    int reads=0, outer=look_scope, *previous=record_look;
    look_scope=bound;
    if (web_target) record_look=&reads;
    Match m = match_subject();
    record_look=previous;
    look_scope=outer;
    int arm = block(level), saved = bound;
    OriginBranches branches={.start=origin.path};
    bool first = true;
    while (indent == arm) {
        origin_branch(&branches,false);
        char *condition = match_pattern(&m, false);
        for (int i=saved;reads && i<bound;++i) {
            look_bindings[i].name=bindings[i].name;
            look_bindings[i].through=reads;
        }
        emit(format("%sif(%s){", first ? "" : "else ", condition));
        first = false;
        char *q = cursor;
        while (q < limit && !*q) ++q;
        if (q < limit && (int)strspn(q, " ") > arm) body(arm);
        else if ((m.subject.type & OPTIONAL) && !m.wildcard && eq(m.seen[m.count - 1], "none"))
            next();
        else fail("expected an indented action body");
        bound = saved;
        emit("}");
    }
    origin_branch(&branches,true);
    match_complete(&m, false);
}
