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
