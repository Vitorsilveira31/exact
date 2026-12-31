// Resource arguments see the root component's state, including declarations
// below the resource. State initializers run in declaration order before
// sources answer (contract/types/src/component.rs). Keep nested states local.
static int state_end_line[MAX_LINES];
static void bind_resource_states(int level) {
    static bool indexed;
    if (indexed || !modern || !native_model_target || !uses_generic_host()) return;
    indexed = true;
    Position start = position();
    skip_line();
    while (indent >= level) {
        if (indent == level && take("view")) break;
        if (indent == level && take("state")) {
            int first = line;
            state_decl();
            state_end_line[first - 1] = line;
        } else skip_line();
    }
    restore(start);
}

static void root_state(void) {
    int after = state_end_line[line - 1];
    if (!after) state_decl();
    else do skip_line(); while (indent >= 0 && line < after);
}

// Only a container can carry a branch's visibility when the slot is
// shared. A bare children instruction must keep its own condition.
static bool alternate_slot(int level) {
    Position start=position();
    bool other=false, filled[2]={false,false};
    bool valid=take("if");
    int container=-1;
    while (valid && indent>=level) {
        skip_line();
        if (indent<level) break;
        if (indent==level) {
            valid=!other && take("else") && end();
            other=true;
            container=-1;
        } else if (take("children")) {
            valid=container>=0 && indent>container && !filled[other] && end();
            filled[other]=true;
        } else if (take("if") || take("for")) valid=false;
        else if (container<0) container=indent;
    }
    restore(start);
    return valid && filled[0] && filled[1];
}

// Resolve providers in their declaring component before entering its view.
// The nearest one shadows outer providers only for this subtree.
static struct {
    char *key, *rhs;
    Expr value;
    int outer;
    const Component *slot_owner;
} provided[256];
static int provided_count, provided_start, active_provider=-1;
static int nearest_provider(int i,const char *key) {
    while (i>=0 && !eq(provided[i].key,key)) i=provided[i].outer;
    return i;
}
static void provide(int level) {
    int depth=block(level);
    while (indent==depth) {
        if (provided_count==256) fail("too many provided names");
        char *key=name();
        for (int i=active_provider;i>=provided_start;i=provided[i].outer)
            if (eq(provided[i].key,key)) fail("duplicate provider %s",key);
        provided[provided_count].outer=active_provider;
        provided[provided_count].slot_owner=NULL;
        active_provider=provided_count;
        provided[provided_count].key=key;
        provided[provided_count++].rhs=take("=") ? p : key;
        skip_line();
    }
}
static void resolve_provided(void) {
    char *at=p;
    for (int j=provided_start;j<provided_count;++j) {
        p=provided[j].rhs;
        space();
        char *start=p;
        Action *a=alpha(*p) ? find_action(name()) : NULL;
        p=start;
        if (a) {
            provided[j].value=(Expr){CALLBACK,action_invocation(PRESS,false)};
            if (!end()) fail("invalid callback provider %s",provided[j].key);
        } else {
            provided[j].value=expression(0);
            if (!end()) fail("invalid provider %s",provided[j].key);
        }
    }
    p=at;
}
static void inject(int level) {
    int depth=block(level);
    while (indent==depth) {
        char *key=name();
        need(":");
        Type t=type();
        int i=nearest_provider(active_provider,key);
        if (i<0) fail("missing provider %s",key);
        Expr e = typed_argument(provided[i].value, t);
        if (t==CALLBACK && take("(")) {
            ActionCall call=callback_call(e);
            for (int j=call.count;j<call.action->count;++j) {
                if (j>call.count) need(",");
                if (type()!=call.action->types[j]) fail("injected action argument mismatch");
            }
            need(")");
        }
        bind(key,e,false);
        next();
    }
}

static bool visit_reads;
// Screen GETs can read a state initialized from outlet props and
// derives. Prepare after that state mounts, before the screen reads the
// answer. A hidden screen must not start a request with stale values.
static bool screen_request(char **projection,int parent,char *visible,const RouteDecl *outlet) {
    char *start=p;
    name(); need("=");
    char *id=name();
    p=start;
    for (int j=0;j<source_count;++j) {
        if (!eq(id,sources[j].name)) continue;
        if (sources[j].post) fail("expected a GET on a route screen");
        int slot=resource_count;
        resource_decl();
        if (resource_count!=slot+1 || resources[slot].family)
            fail("expected one GET per screen resource");
        resources[slot].after=-1;
        visit_reads=true;
        char *gate=parent<0 ? "1" : format("nodes[%d].visible",parent);
        // A direct screen read starts before its outlet first appears. The
        // mount below evaluates its initial state again when it becomes visible.
        if (outlet) gate=format("equal(nav_top(%s)->name,\"%s\")",active_stack,outlet->name);
        *projection=format("%sif (%s && (%s)) {%s source_visit(&resources[%d],nav_top(%s)->id+1);}"
                           "else {source_prepare(&resources[%d],\"\",NULL,false);source_visit(&resources[%d],0);}\n",
                           *projection ? *projection : "",gate,outlet ? "1" : visible,resources[slot].prepare,slot,active_stack,slot,slot);
        return true;
    }
    return false;
}

static int outlet_depth;
static void component_resource(const RouteDecl *outlet,int parent,char *visible) {
    if (web_target && page_block_ahead()) {
        if (in_repeat || count==MAX_NODES) fail("expected one owner for a paginated resource");
        char *gate=parent<0 ? "1" : format("nodes[%d].visible",parent);
        page_gate=format("(%s && (%s))",gate,visible);
        int slot=resource_count;
        resource_decl();
        page_gate="1";
        if (!resources[slot].pages) fail("expected a paginated source");
        char *prior=component_values[count];
        component_values[count]=format("%s%s\n",prior ? prior : "",resources[resource_count-1].prepare);
        return;
    }
    if (web_target && (outlet || outlet_depth) && !in_repeat && count<MAX_NODES &&
        screen_request(&component_values[count],parent,visible,outlet)) return;
    char *key=name();
    need("=");
    char *id=name();
    if (!eq(id,"exactViewport") && !eq(id,"exactPage"))
        fail("expected a device fact in this component");
    int i=provider_count;
    provider_decl(key,id);
    after_derive[i]=derives;
}

// Like contract/types/src/prop_defaults.rs, check a default even when
// callers override it. Bind in file scope, never in the scope of the use
// or of a preceding prop. A stored expression is read only if selected.
typedef struct {
    char *start;
    Position after;
    Type type;
    Expr fallback;
    bool typed_callback;
} PropDefault;
static PropDefault prop_defaults[MAX_LINES];
static int prop_default_count;

static Expr noop_default(Action signature) {
    need("noop");
    if (action_count==MAX_LINES) fail("too many actions");
    Action *a=&actions[action_count];
    *a=signature;
    char *args=a->count ? "" : "void";
    for (int i=0;i<a->count;++i)
        args=format("%s%s%s",args,i?",":"",ctype_name(a->types[i]));
    emit(format("[[maybe_unused]] static void act%d(%s) {}",action_count++,args));
    return callback_value((ActionCall){a,0,""});
}

// An action prop receives the unbound suffix of a partially applied action.
// Bare action props keep their legacy wildcard behavior.
static void check_callback_prop(const Action *signature,const Expr *arg) {
    if (!arg) return;
    if (arg->type!=CALLBACK) fail("type-action-signature: expected an action");
    ActionCall call=callback_call(*arg);
    if (signature->count!=call.action->count-call.count)
        fail("type-action-signature: wrong remaining argument count for '%s'",call.action->name);
    for (int i=0;i<signature->count;++i)
        if (!worker_compatible(signature->types[i],call.action->types[call.count+i]))
            fail("type-action-signature: wrong argument %d for '%s'",i,call.action->name);
}

static Expr prop_type(Type *t,const Expr *arg) {
    space();
    char *start=p;
    for (int j=0;j<prop_default_count;++j) {
        const PropDefault *def=prop_defaults+j;
        if (def->start!=start) continue;
        restore(def->after);
        *t=def->type;
        if (def->typed_callback) check_callback_prop(callback_call(def->fallback).action,arg);
        return def->fallback;
    }
    // A stack row is one built-in Entry. Its list and a user-declared
    // record named Entry still go through the ordinary type parser.
    if (router && take_stack_entry() && !take("[")) *t=ENTRY;
    else {
        p=start;
        *t=type();
    }
    if (take("?")) *t|=OPTIONAL;
    Action signature={.name=""};
    space();
    bool typed_callback=*t==CALLBACK && *p=='(';
    if (typed_callback) {
        callback_signature(&signature);
        check_callback_prop(&signature,arg);
    }
    if (!take("=")) return (Expr){0};
    if (prop_default_count==MAX_LINES) fail("too many prop defaults");
    int outer=scope;
    scope=bound;
    Expr value=*t==CALLBACK ? noop_default(signature)
        : component_argument(typed_empty(expression(0),*t),*t);
    scope=outer;
    prop_defaults[prop_default_count++]=(PropDefault){start,position(),*t,value,typed_callback};
    return value;
}

// Index after the file's shapes and pure functions, including those
// declared below the first component. Leave ordinary declarations lazy.
static void index_defaults(Position header) {
    restore(header);
    Type t;
    if (strchr(p,'=') && take("(") && !take(")")) {
        do {
            name();
            need(":");
            prop_type(&t,NULL);
        } while (take(","));
        need(")");
    }
    skip_line();
    if (indent<=0) return;
    int member=indent;
    if (take("slot")) {
        skip_line();
        while (indent>member) skip_line();
    }
    if (indent!=member || !take("props")) return;
    skip_line();
    while (indent>member) {
        if (strchr(p,'=')) {
            name();
            need(":");
            prop_type(&t,NULL);
            next();
        } else skip_line();
    }
}

// A call-shaped prop can be a function result or a partially applied
// action. Use the callee's declared parameter, even when both namespaces
// contain the same name. The caller restores the argument position.
enum ParameterKind { NO_PARAMETER, VALUE_PARAMETER, ACTION_PARAMETER };
static enum ParameterKind parameter_kind(Component *def, char *key) {
    restore(def->at);
    if (take("(") && !take(")")) {
        do {
            char *param=name();
            need(":");
            if (eq(param,key)) return take("action") ? ACTION_PARAMETER : VALUE_PARAMETER;
            Type t;
            prop_type(&t,NULL);
        } while (take(","));
        need(")");
    }
    int member=block(0);
    if (take("slot")) {
        next();
        while (indent>member) skip_line();
    }
    if (take("props")) {
        int row=block(member);
        while (indent==row) {
            if (take(key)) { need(":"); return take("action") ? ACTION_PARAMETER : VALUE_PARAMETER; }
            skip_line();
        }
    }
    return NO_PARAMETER;
}

// A two-way binding supplies the callee's value and action props.
static void binding_keys(Component *def,char **keys,int count) {
    if (count>62) fail("too many component arguments");
    Position caller=position();
    restore(def->at);
    skip_line();
    int member=indent;
    while (member>0 && indent>=member) {
        if (indent==member && take("bind")) break;
        if (indent==member && take("view")) fail("component '%s' has no binding",def->id);
        skip_line();
    }
    if (member<=0 || indent!=member) fail("component '%s' has no binding",def->id);
    keys[count]=name();
    need("=");
    keys[count+1]=name();
    restore(caller);
    for (int j=0;j<count;++j)
        if (eq(keys[j],keys[count]) || eq(keys[j],keys[count+1])) fail("duplicate binding argument");
}
static void binding_arguments(Component *def,char **keys,Expr *args,int count) {
    binding_keys(def,keys,count);
    Binding *state=lookup(name());
    char *field=NULL;
    args[count]=binding_value(state,&field);
    Type t=args[count].type;
    if (t!=STRING && t!=BOOL && t!=NUMBER && !id_type(t)) fail("expected a scalar binding");
    if (action_count==MAX_LINES) fail("too many actions");
    Action *setter=&actions[action_count];
    *setter=(Action){.name="",.params={""},.types={t},.count=1};
    emit(format("[[maybe_unused]] static void act%d(%s value) {%s}",action_count++,ctype_name(t),
                binding_edit(state,field,(Expr){t,"value"})));
    args[count+1]=callback_value((ActionCall){setter,0,""});
}
