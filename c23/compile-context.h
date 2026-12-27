// Resolve providers in their declaring component before entering its view.
// The nearest one shadows outer providers only for this subtree.
static struct {
    char *key, *rhs;
    Expr value;
    int outer;
} provided[256];
static int provided_count, provided_start, active_provider=-1;
static void provide(int level) {
    int depth=block(level);
    while (indent==depth) {
        if (provided_count==256) fail("too many provided names");
        char *key=name();
        for (int i=active_provider;i>=provided_start;i=provided[i].outer)
            if (eq(provided[i].key,key)) fail("duplicate provider %s",key);
        provided[provided_count].outer=active_provider;
        active_provider=provided_count;
        provided[provided_count].key=key;
        provided[provided_count++].rhs=shop_app && eq(key,"searchEmptyAtLimit")?"false":take("=") ? p : key;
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
        int i=active_provider;
        while (i>=0 && !eq(provided[i].key,key)) i=provided[i].outer;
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
